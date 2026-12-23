#include "JoinMariadb.h"
#include <catch2/catch_all.hpp>
#include <string>

namespace orm = LazyOrm;

namespace {
class FilteredJoin : public orm::JoinMariadb {
public:
    void setWhere(const orm::WhereFilter &filter) { mWhereFilter = filter; }
    void setHaving(const orm::HavingFilter &filter) { mHavingFilter = filter; }
};

orm::LazyOrm table(const std::string &name, const std::string &column)
{
    orm::LazyOrm query;
    query[orm::SELECT] = name;
    query << column;
    return query;
}

void compose(orm::JoinMariadb &join)
{
    join[orm::Primary] = table("users", "id");
    join[orm::Joins] = {{orm::LeftJoin, table("orders", "total"), "user_id", "id"}};
}
}

TEST_CASE("JoinMariadb binds WHERE and HAVING values", "[join][parameterized]")
{
    const std::string hostile = "x' OR '1'='1";
    FilteredJoin join;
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
