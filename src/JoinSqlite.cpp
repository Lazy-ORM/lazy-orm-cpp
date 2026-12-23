#include "JoinSqlite.h"
#include "JoinHelpers.h"
#include "FilterSql.h"

namespace LazyOrm {

namespace {
class SqliteWhereFilter : public WhereFilter {
public:
    explicit SqliteWhereFilter(const WhereFilter &filter) : WhereFilter(filter) {}
private:
    std::string string_join(const std::string &delimiter, const std::vector<DbVariant> &container) const override {
        (void)delimiter;
        bool ok = true;
        const std::string rendered = FilterSql::condition(container, SqlComposition::Dialect::SQLite, {}, &ok);
        return ok ? rendered : std::string{};
    }
};

class SqliteHavingFilter : public SqliteWhereFilter {
public:
    explicit SqliteHavingFilter(const WhereFilter &filter) : SqliteWhereFilter(filter) {}
private:
    std::string leadingString() const override { return " HAVING "; }
};
}

JoinSqlite::JoinSqlite() {}

std::string JoinSqlite::propertiesToJoinedString(const LazyOrm &lazyOrm) const
{
    return JoinHelpers::propertiesToJoinedString(
        lazyOrm, SqlComposition::Dialect::SQLite,
        [this](const std::string &delim, const std::vector<std::string> &items) {
            return string_join(delim, items);
        });
}

std::string JoinSqlite::joinedToString(const Joined &joined) const
{
    return JoinHelpers::joinedToString(primaryOne(), joined, SqlComposition::Dialect::SQLite, true);
}

std::string JoinSqlite::queryString() const
{
    return JoinHelpers::assembleQuery(
        minQueryString(),
        mWhereFilter.empty() ? std::string{} : SqliteWhereFilter(mWhereFilter).toString(),
        !mWhereFilter.empty(),
        mHavingFilter.empty() ? std::string{} : SqliteHavingFilter(mHavingFilter).toString(),
        !mHavingFilter.empty(),
        mFilter);
}

std::string JoinSqlite::makeCondition(const Joined &j) const
{
    return JoinHelpers::makeCondition(primaryOne(), j, SqlComposition::Dialect::SQLite);
}

}
