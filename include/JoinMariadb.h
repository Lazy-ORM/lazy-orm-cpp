#ifndef JOINMARIADB_H
#define JOINMARIADB_H

#include "JoinAbstract.h"


namespace LazyOrm {

class JoinMariadb : public JoinAbstract
{
private:
    MariadbFilteringLazy mFilter;
    std::string  makeCondition (const Joined &j) const;

public:
    JoinMariadb();
#if defined(LAZYORM_WITH_OVEN)
    explicit JoinMariadb(const oven::OvenContext &context) : JoinMariadb() { setContext(context); }
#endif

    std::string propertiesToJoinedString(const LazyOrm &lazyOrm) const override;
    std::string joinedToString(const Joined &joined) const override;
    std::string queryString() const override;
    // Same statement as queryString(), with WHERE, HAVING and LIMIT values
    // bound as `?` parameters. Empty when the query is invalid.
    ParameterizedQuery buildParameterized() const;
};

}

#endif // JOINMARIADB_H
