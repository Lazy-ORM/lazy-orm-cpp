#include "JoinMariadb.h"
#include "JoinPostgre.h"
#include "JoinSqlite.h"
#include <catch2/catch_all.hpp>
#include <string>

namespace orm = LazyOrm;

namespace {
template <class JoinType>
class FilteredJoin : public JoinType {
public:
    void setWhere(const orm::WhereFilter &filter) { this->mWhereFilter = filter; }
    void setHaving(const orm::HavingFilter &filter) { this->mHavingFilter = filter; }
};

orm::LazyOrm table(const std::string &name, const std::string &column)
{
    orm::LazyOrm query;
    query[orm::SELECT] = name;
    query << column;
    return query;
}

template <class JoinType>
void compose(JoinType &join)
{
    join[orm::Primary] = table("users", "id");
    join[orm::Joins] = {{orm::LeftJoin, table("orders", "total"), "user_id", "id"}};
}
}

TEST_CASE("JoinMariadb binds WHERE and HAVING values", "[join][parameterized]")
{
    const std::string hostile = "x' OR '1'='1";
    FilteredJoin<orm::JoinMariadb> join;
    compose(join);
    join.setWhere(orm::WhereFilter{{"name", hostile}});
    join.setHaving(orm::HavingFilter{{"[func]COUNT(*)", ">", 7}});

    const auto bound = join.buildParameterized();
    REQUIRE_FALSE(bound.sql.empty());
    CHECK(bound.sql.find(hostile) == std::string::npos);
    CHECK(bound.sql.find("OR '1'") == std::string::npos);
    CHECK(bound.sql.find("`name` = ?") != std::string::npos);
    CHECK(bound.sql.find("HAVING") != std::string::npos);
    REQUIRE(bound.params.size() == 2);
    CHECK(bound.params[0].toString() == hostile);
    CHECK(bound.params[1].toString() == "7");
}

TEST_CASE("JoinMariadb parameterized form without filters and when invalid", "[join][parameterized]")
{
    orm::JoinMariadb join;
    CHECK(join.buildParameterized().sql.empty());
    compose(join);
    const auto bound = join.buildParameterized();
    CHECK(bound.params.empty());
    CHECK(bound.sql.find("LEFT JOIN `orders` ON `users`.`id` = `orders`.`user_id`") != std::string::npos);

    // Whatever queryString() rejects, buildParameterized() rejects too.
    join[orm::Joins] = {{orm::FullJoin, table("orders", "total"), "user_id", "id"}};
    CHECK(join.queryString().empty());
    CHECK(join.buildParameterized().sql.empty());
}

TEST_CASE("JoinPostgre quotes identifiers with double quotes, supports FULL JOIN, and binds $N parameters", "[join][parameterized][postgre]")
{
    const std::string hostile = "x' OR '1'='1";
    FilteredJoin<orm::JoinPostgre> join;
    compose(join);
    join.setWhere(orm::WhereFilter{{"name", hostile}});
    join.setHaving(orm::HavingFilter{{"[func]COUNT(*)", ">", 7}});

    const auto sql = join.queryString();
    REQUIRE_FALSE(sql.empty());
    CHECK(sql.find("\"users\".\"id\"") != std::string::npos);
    CHECK(sql.find("\"orders\".\"total\"") != std::string::npos);
    CHECK(sql.find("FROM \"users\"") != std::string::npos);
    CHECK(sql.find("LEFT JOIN \"orders\" ON \"users\".\"id\" = \"orders\".\"user_id\"") != std::string::npos);
    CHECK(sql.find("`") == std::string::npos);

    const auto bound = join.buildParameterized();
    REQUIRE_FALSE(bound.sql.empty());
    CHECK(bound.sql.find(hostile) == std::string::npos);
    CHECK(bound.sql.find("\"name\" = $1") != std::string::npos);
    CHECK(bound.sql.find("HAVING (COUNT(*) > $2)") != std::string::npos);
    REQUIRE(bound.params.size() == 2);
    CHECK(bound.params[0].toString() == hostile);
    CHECK(bound.params[1].toString() == "7");

    orm::JoinPostgre fullJoin;
    fullJoin[orm::Primary] = table("users", "id");
    fullJoin[orm::Joins] = {{orm::FullJoin, table("orders", "total"), "user_id", "id"}};
    CHECK(fullJoin.queryString().find("FULL JOIN \"orders\" ON \"users\".\"id\" = \"orders\".\"user_id\"") != std::string::npos);
    CHECK(fullJoin.buildParameterized().sql.find("FULL JOIN \"orders\" ON \"users\".\"id\" = \"orders\".\"user_id\"") != std::string::npos);

    orm::JoinPostgre invalid;
    CHECK(invalid.queryString().empty());
    CHECK(invalid.buildParameterized().sql.empty());
}

TEST_CASE("JoinSqlite supports FULL JOIN and binds ? parameters", "[join][parameterized][sqlite]")
{
    const std::string hostile = "x' OR '1'='1";
    FilteredJoin<orm::JoinSqlite> join;
    compose(join);
    join.setWhere(orm::WhereFilter{{"name", hostile}});
    join.setHaving(orm::HavingFilter{{"[func]COUNT(*)", ">", 7}});

    const auto sql = join.queryString();
    REQUIRE_FALSE(sql.empty());
    CHECK(sql.find("`users`.`id`") != std::string::npos);
    CHECK(sql.find("LEFT JOIN `orders` ON `users`.`id` = `orders`.`user_id`") != std::string::npos);

    const auto bound = join.buildParameterized();
    REQUIRE_FALSE(bound.sql.empty());
    CHECK(bound.sql.find(hostile) == std::string::npos);
    CHECK(bound.sql.find("`name` = ?") != std::string::npos);
    CHECK(bound.sql.find("HAVING (COUNT(*) > ?)") != std::string::npos);
    REQUIRE(bound.params.size() == 2);
    CHECK(bound.params[0].toString() == hostile);
    CHECK(bound.params[1].toString() == "7");

    orm::JoinSqlite fullJoin;
    fullJoin[orm::Primary] = table("users", "id");
    fullJoin[orm::Joins] = {{orm::FullJoin, table("orders", "total"), "user_id", "id"}};
    CHECK(fullJoin.queryString().find("FULL JOIN `orders` ON `users`.`id` = `orders`.`user_id`") != std::string::npos);
    CHECK(fullJoin.buildParameterized().sql.find("FULL JOIN `orders` ON `users`.`id` = `orders`.`user_id`") != std::string::npos);

    orm::JoinSqlite invalid;
    CHECK(invalid.queryString().empty());
    CHECK(invalid.buildParameterized().sql.empty());
}
