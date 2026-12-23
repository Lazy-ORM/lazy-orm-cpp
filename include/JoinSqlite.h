#ifndef JOINSQLITE_H
#define JOINSQLITE_H

#include "JoinAbstract.h"
#include "SqliteFilteringLazy.h"

namespace LazyOrm {

class JoinSqlite : public JoinAbstract
{
private:
    SqliteFilteringLazy mFilter;
    std::string makeCondition(const Joined &j) const;

public:
    JoinSqlite();
#if defined(LAZYORM_WITH_OVEN)
    explicit JoinSqlite(const oven::OvenContext &context) : JoinSqlite() { setContext(context); }
#endif

    std::string propertiesToJoinedString(const LazyOrm &lazyOrm) const override;
    std::string joinedToString(const Joined &joined) const override;
    std::string queryString() const override;
    // Same statement as queryString(), with WHERE, HAVING and LIMIT values
    // bound as `?` parameters. Empty when the query is invalid.
    ParameterizedQuery buildParameterized() const;
};

}

#endif // JOINSQLITE_H
