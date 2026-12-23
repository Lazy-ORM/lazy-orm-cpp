#include "JoinMariadb.h"
#include "JoinHelpers.h"

namespace LazyOrm {

JoinMariadb::JoinMariadb() {}

std::string JoinMariadb::propertiesToJoinedString(const LazyOrm &lazyOrm) const
{
    return JoinHelpers::propertiesToJoinedString(
        lazyOrm, SqlComposition::Dialect::MariaDB,
        [this](const std::string &delim, const std::vector<std::string> &items) {
            return string_join(delim, items);
        });
}

std::string JoinMariadb::joinedToString(const Joined &joined) const
{
    return JoinHelpers::joinedToString(primaryOne(), joined, SqlComposition::Dialect::MariaDB, false);
}

std::string JoinMariadb::queryString() const
{
    return JoinHelpers::assembleQuery(
        minQueryString(),
        mWhereFilter.toString(),
        !mWhereFilter.empty(),
        mHavingFilter.toString(),
        !mHavingFilter.empty(),
        mFilter);
}

std::string JoinMariadb::makeCondition(const Joined &j) const
{
    return JoinHelpers::makeCondition(primaryOne(), j, SqlComposition::Dialect::MariaDB);
}

}
