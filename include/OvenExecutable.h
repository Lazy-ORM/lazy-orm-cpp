#ifndef OVENEXECUTABLE_H
#define OVENEXECUTABLE_H

// Included only when LazyOrm is built with LAZYORM_WITH_OVEN. Oven only
// forward-declares LazyOrm's query classes, so there is no include cycle.
#include <oven/lazy/QueryBinding.h>

#include <utility>

namespace LazyOrm {

// Execution through lazy-orm-oven, shared by the query roots (AbstractLazy and
// JoinAbstract). Oven receives the query object itself, inspects its type,
// routes it and runs its parameterized SQL.
//
// - run() throws oven::Error if the query cannot be accepted; otherwise the
//   callback runs exactly once with the Result, possibly on another thread.
// - A query object executes once at a time (oven::ErrorCode::QueryAlreadyRunning).
//   SQL and parameters are captured by run(), so the object may then be changed.
// - A copy has the same context and starts idle. Assignment takes the source's
//   context and keeps this object's own running state.
template <class Query>
class OvenExecutable
{
public:
    void setContext(const oven::OvenContext &context) { mOven.setContext(context); }
    const oven::OvenContext &context() const noexcept { return mOven.context(); }
    bool isRunning() const noexcept { return mOven.running(); }

    void run(oven::QueryCallback callback) const
    {
        mOven.submit(static_cast<const Query &>(*this), std::move(callback));
    }
#if OVEN_HAS_COROUTINES
    // LazyOrm::Result result = co_await query.run();
    oven::QueryAwaiter<Query> run() const
    {
        return mOven.awaitable(static_cast<const Query &>(*this));
    }
#endif

protected:
    ~OvenExecutable() = default;
    OvenExecutable() = default;
    OvenExecutable(const OvenExecutable &) = default;
    OvenExecutable &operator=(const OvenExecutable &) = default;

private:
    oven::QueryBinding mOven;
};

}

#endif // OVENEXECUTABLE_H
