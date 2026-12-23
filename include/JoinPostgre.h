#ifndef JOINPOSTGRE_H
#define JOINPOSTGRE_H

#include "JoinAbstract.h"
#include "PostgreFilteringLazy.h"

namespace LazyOrm {

class JoinPostgre : public JoinAbstract
{
private:
    PostgreFilteringLazy mFilter;
    std::string makeCondition(const Joined &j) const;

public:
    JoinPostgre();
#if defined(LAZYORM_WITH_OVEN)
    explicit JoinPostgre(const oven::OvenContext &context) : JoinPostgre() { setContext(context); }
#endif

    std::string propertiesToJoinedString(const LazyOrm &lazyOrm) const override;
    std::string joinedToString(const Joined &joined) const override;
    std::string queryString() const override;
    // Same statement as queryString(), with WHERE, HAVING and LIMIT values
    // bound as `$N` parameters. Empty when the query is invalid.
    ParameterizedQuery buildParameterized() const;
};

}

#endif // JOINPOSTGRE_H
