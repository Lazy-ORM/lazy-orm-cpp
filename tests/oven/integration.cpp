// LazyOrm's execution API through lazy-orm-oven (LAZYORM_WITH_OVEN=ON).
// SQLite cases always run. Server cases run when OVEN_TEST_MARIADB or
// OVEN_TEST_POSTGRES is set to host:port:user:password:database.
#include <oven/Oven.h>
#include <oven/sql/Database.h>

#include "JoinMariadb.h"
#include "JoinPostgre.h"
#include "JoinSqlite.h"
#include "LazyOrm.h"
#include "ResultRow.h"

#include <catch2/catch_all.hpp>

#include <atomic>
#include <chrono>
#include <coroutine>
#include <cstdlib>
#include <future>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>

namespace orm = LazyOrm;
using oven::ErrorCode;

namespace {

const char *kSlowSql =
    "WITH RECURSIVE c(x) AS (SELECT 1 UNION ALL SELECT x + 1 FROM c WHERE x < 3000000) "
    "SELECT count(*) AS n FROM c";

oven::SqlDatabaseConfig sqlite(const std::string &name)
{
    oven::SqlDatabaseConfig db;
    db.name = name;
    db.dbms = oven::Dbms::SQLite;
    db.filename = ":memory:";
    return db;
}

std::optional<oven::SqlDatabaseConfig> server(const char *variable, const std::string &name, oven::Dbms dbms)
{
    const char *value = std::getenv(variable);
    if (!value || !*value) return std::nullopt;
    std::istringstream in(value);
    oven::SqlDatabaseConfig db;
    std::string port;
    std::getline(in, db.host, ':');
    std::getline(in, port, ':');
    std::getline(in, db.user, ':');
    std::getline(in, db.password, ':');
    std::getline(in, db.database);
    db.port = static_cast<std::uint16_t>(std::stoi(port));
    db.name = name;
    db.dbms = dbms;
    return db;
}

oven::OvenConfig sqliteConfig()
{
    oven::OvenConfig config;
    config.databases = {sqlite("main"), sqlite("other")};
    config.routing.defaultDatabase = "main";
    config.routing.tables.push_back({"people", "main", "", "persons"});
    config.routing.tables.push_back({"pets", "main", "", ""});
    config.routing.tables.push_back({"remote", "other", "", ""});
    return config;
}

struct Fixture
{
    Fixture()
    {
        oven.initialize(sqliteConfig());
        context = oven.context();
        context.database("main").executeSync(
            {"CREATE TABLE persons (id INTEGER PRIMARY KEY, name TEXT)", {}});
    }
    ~Fixture() { oven.shutdown(); }
    oven::Oven oven;
    oven::OvenContext context;
};

template <class Query>
orm::Result execute(Query &query)
{
    std::promise<orm::Result> promise;
    auto future = promise.get_future();
    query.run([&](const orm::Result &result) { promise.set_value(result); });
    REQUIRE(future.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
    return future.get();
}

template <class F>
ErrorCode codeOf(F &&f)
{
    try {
        f();
    } catch (const oven::Error &error) {
        return error.code();
    }
    FAIL("expected oven::Error");
    return ErrorCode::Internal;
}

struct Detached
{
    struct promise_type
    {
        Detached get_return_object() noexcept { return {}; }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_never final_suspend() noexcept { return {}; }
        void return_void() noexcept {}
        void unhandled_exception() noexcept { std::terminate(); }
    };
};

orm::LazyOrm selectNames(const std::string &table)
{
    orm::LazyOrm query;
    query[orm::SELECT] = table;
    query << "name";
    return query;
}

class FilteredJoin : public orm::JoinMariadb
{
public:
    using orm::JoinMariadb::JoinMariadb;
    void setWhere(const orm::WhereFilter &filter) { mWhereFilter = filter; }
    void setHaving(const orm::HavingFilter &filter) { mHavingFilter = filter; }
};

}  // namespace

TEMPLATE_TEST_CASE("context construction, copy and assignment", "[oven][context]",
                   orm::LazyOrm, orm::MariadbLazy, orm::PostgreLazy, orm::SqliteLazy,
                   orm::JoinMariadb, orm::JoinPostgre, orm::JoinSqlite)
{
    static_assert(!std::is_convertible_v<oven::OvenContext, TestType>);
    Fixture f;
    TestType unbound;
    CHECK_FALSE(unbound.context().valid());
    CHECK_FALSE(unbound.isRunning());

    TestType bound(f.context);
    CHECK(bound.context() == f.context);

    TestType copy(bound);
    CHECK(copy.context() == f.context);
    CHECK_FALSE(copy.isRunning());

    TestType assigned;
    assigned = bound;
    CHECK(assigned.context() == f.context);

    // Assignment takes the source's context, including an empty one.
    assigned = unbound;
    CHECK_FALSE(assigned.context().valid());
    assigned.setContext(f.context);
    CHECK(assigned.context() == f.context);
}

TEST_CASE("conversion between query types keeps the context", "[oven][context]")
{
    Fixture f;
    orm::SqliteLazy specific(f.context);
    const orm::LazyOrm generic(specific);
    CHECK(generic.context() == f.context);
}

TEST_CASE("callback and coroutine execution of a routed query", "[oven][execute]")
{
    Fixture f;
    orm::LazyOrm insert(f.context);
    insert[orm::INSERT] = "people";
    insert["name"] = "anya";
    CHECK(execute(insert).affectedRows() == 1);
    CHECK(insert.tableName() == "people");  // routed on a copy

    std::promise<std::string> outcome;
    auto future = outcome.get_future();
    auto task = [&]() -> Detached {
        orm::LazyOrm query(f.context);
        query[orm::SELECT] = "people";
        query << "name";
        orm::Result result = co_await query.run();
        outcome.set_value(result.size() == 1 ? result[0]["name"].toString() : "unexpected");
    };
    task();
    REQUIRE(future.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
    CHECK(future.get() == "anya");
}

TEST_CASE("DBMS-specific types are routed or rejected, never converted", "[oven][dbms]")
{
    Fixture f;
    orm::SqliteLazy lite(f.context);
    lite[orm::SELECT] = "people";
    lite << "name";
    CHECK(execute(lite).queryState() == orm::QuerySuccess);

    orm::MariadbLazy maria(f.context);
    maria[orm::SELECT] = "people";
    maria << "name";
    CHECK(codeOf([&] { maria.run([](const orm::Result &) {}); }) == ErrorCode::DbmsMismatch);
    CHECK_FALSE(maria.isRunning());

    orm::PostgreLazy postgres(f.context);
    postgres[orm::SELECT] = "people";
    postgres << "name";
    CHECK(codeOf([&] { postgres.run([](const orm::Result &) {}); }) == ErrorCode::DbmsMismatch);
}

TEST_CASE("joins are rejected across databases and dialects", "[oven][join]")
{
    Fixture f;
    orm::JoinMariadb cross(f.context);
    cross[orm::Primary] = selectNames("people");
    cross[orm::Joins] = {{orm::LeftJoin, selectNames("remote"), "owner", "id"}};
    CHECK(codeOf([&] { cross.run([](const orm::Result &) {}); }) == ErrorCode::CrossDatabaseQuery);
    CHECK_FALSE(cross.isRunning());

    orm::JoinMariadb wrongDialect(f.context);
    wrongDialect[orm::Primary] = selectNames("people");
    wrongDialect[orm::Joins] = {{orm::LeftJoin, selectNames("pets"), "owner", "id"}};
    CHECK(codeOf([&] { wrongDialect.run([](const orm::Result &) {}); }) == ErrorCode::DbmsMismatch);
}

TEST_CASE("overlapping runs of one query object are rejected", "[oven][concurrency]")
{
    Fixture f;
    orm::LazyOrm slow(f.context);
    slow[orm::RAW_QUERY] = kSlowSql;
    std::promise<void> done;
    auto future = done.get_future();
    slow.run([&](const orm::Result &) { done.set_value(); });
    CHECK(slow.isRunning());
    CHECK(codeOf([&] { slow.run([](const orm::Result &) {}); }) == ErrorCode::QueryAlreadyRunning);

    orm::LazyOrm copy(slow);
    CHECK_FALSE(copy.isRunning());
    slow = orm::LazyOrm(f.context);
    CHECK(slow.isRunning());

    orm::LazyOrm other(f.context);
    other[orm::RAW_QUERY] = "SELECT 1";
    CHECK(execute(other).queryState() == orm::QuerySuccess);
    REQUIRE(future.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
    CHECK(execute(copy).queryState() == orm::QuerySuccess);
}

TEST_CASE("a query object is reusable after a failure", "[oven][error]")
{
    Fixture f;
    orm::LazyOrm query(f.context);
    query[orm::RAW_QUERY] = "SELECT * FROM missing";
    CHECK(execute(query).queryState() == orm::QueryFailed);
    CHECK_FALSE(query.isRunning());
    query[orm::RAW_QUERY] = "SELECT 1";
    CHECK(execute(query).queryState() == orm::QuerySuccess);
}

TEST_CASE("shutdown drains queries and invalidates contexts", "[oven][shutdown]")
{
    oven::Oven app;
    app.initialize(sqliteConfig());
    orm::LazyOrm query(app.context());
    query[orm::RAW_QUERY] = kSlowSql;
    std::atomic<bool> finished{false};
    query.run([&](const orm::Result &) { finished = true; });
    app.shutdown();
    CHECK(finished);
    CHECK_FALSE(query.context().valid());
    CHECK(codeOf([&] { query.run([](const orm::Result &) {}); }) == ErrorCode::InvalidContext);
    CHECK_FALSE(query.isRunning());

    app.initialize(sqliteConfig());
    CHECK(codeOf([&] { query.run([](const orm::Result &) {}); }) == ErrorCode::InvalidContext);
    query.setContext(app.context());
    CHECK(execute(query).queryState() == orm::QuerySuccess);
    app.shutdown();
}

TEST_CASE("MariaDB join binds WHERE and HAVING on a real server", "[oven][join][mariadb]")
{
    auto maria = server("OVEN_TEST_MARIADB", "maria", oven::Dbms::MariaDB);
    if (!maria) SKIP("OVEN_TEST_MARIADB is not set");
    oven::OvenConfig config;
    config.databases = {*maria};
    config.routing.tables.push_back({"owners", "maria", "", "lz_owners"});
    config.routing.tables.push_back({"orders", "maria", "", "lz_orders"});
    oven::Oven app;
    app.initialize(config);
    auto db = app.context().database("maria");
    db.executeSync({"DROP TABLE IF EXISTS lz_owners, lz_orders", {}});
    db.executeSync({"CREATE TABLE lz_owners (id INT PRIMARY KEY, name VARCHAR(64))", {}});
    db.executeSync({"CREATE TABLE lz_orders (user_id INT, total INT)", {}});
    db.executeSync({"INSERT INTO lz_owners VALUES (1, 'o''brien'), (2, 'other')", {}});
    db.executeSync({"INSERT INTO lz_orders VALUES (1, 5), (1, 6), (2, 7)", {}});

    auto join = [&](const std::string &name, int minimum) {
        FilteredJoin query(app.context());
        orm::LazyOrm primary = selectNames("owners");
        orm::LazyOrm joined;
        joined[orm::SELECT] = "orders";
        joined << "[func]SUM(`lz_orders`.`total`)";
        query[orm::Primary] = primary;
        query[orm::Joins] = {{orm::InnerJoin, joined, "user_id", "id"}};
        query.setWhere(orm::WhereFilter{{"name", name}});
        query.setHaving(orm::HavingFilter{{"[func]COUNT(*)", ">", minimum}});
        return execute(query);
    };

    const auto hit = join("o'brien", 1);
    INFO(hit.errorMessage());
    REQUIRE(hit.queryState() == orm::QuerySuccess);
    CHECK(hit.size() == 1);
    CHECK(join("o'brien", 2).size() == 0);
    const auto hostile = join("x' OR '1'='1", 0);
    CHECK(hostile.queryState() == orm::QuerySuccess);
    CHECK(hostile.size() == 0);

    db.executeSync({"DROP TABLE lz_owners, lz_orders", {}});
    app.shutdown();
}

TEST_CASE("PostgreLazy runs on a real server", "[oven][dbms][postgres]")
{
    auto postgres = server("OVEN_TEST_POSTGRES", "pg", oven::Dbms::PostgreSQL);
    if (!postgres) SKIP("OVEN_TEST_POSTGRES is not set");
    oven::OvenConfig config;
    config.databases = {*postgres};
    config.routing.defaultDatabase = "pg";
    oven::Oven app;
    app.initialize(config);
    orm::PostgreLazy query(app.context());
    query[orm::RAW_QUERY] = "SELECT 40 + $1::int AS answer";
    query << std::pair<orm::DbVariant, orm::DbVariant>{"p", 2};
    const auto result = execute(query);
    INFO(result.errorMessage());
    REQUIRE(result.size() == 1);
    app.shutdown();
}
