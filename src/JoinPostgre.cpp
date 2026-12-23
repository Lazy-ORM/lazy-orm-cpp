#include "JoinPostgre.h"
#include "JoinHelpers.h"
#include "WhereFilterPostgre.h"

namespace LazyOrm {

namespace {
class PostgreHavingFilter : public WhereFilterPostgre {
public:
    explicit PostgreHavingFilter(const WhereFilter &filter) : WhereFilterPostgre(filter) {}
private:
    std::string leadingString() const override { return " HAVING "; }
};
}

JoinPostgre::JoinPostgre() {}

std::string JoinPostgre::propertiesToJoinedString(const LazyOrm &lazyOrm) const
{
    return JoinHelpers::propertiesToJoinedString(
        lazyOrm, SqlComposition::Dialect::PostgreSQL,
        [this](const std::string &delim, const std::vector<std::string> &items) {
            return string_join(delim, items);
        });
}

std::string JoinPostgre::joinedToString(const Joined &joined) const
{
    return JoinHelpers::joinedToString(primaryOne(), joined, SqlComposition::Dialect::PostgreSQL, true);
}

std::string JoinPostgre::queryString() const
{
    return JoinHelpers::assembleQuery(
        minQueryString('"'),
        mWhereFilter.empty() ? std::string{} : WhereFilterPostgre(mWhereFilter).toString(),
        !mWhereFilter.empty(),
        mHavingFilter.empty() ? std::string{} : PostgreHavingFilter(mHavingFilter).toString(),
        !mHavingFilter.empty(),
        mFilter);
}

std::string JoinPostgre::makeCondition(const Joined &j) const
{
    return JoinHelpers::makeCondition(primaryOne(), j, SqlComposition::Dialect::PostgreSQL);
}

}
