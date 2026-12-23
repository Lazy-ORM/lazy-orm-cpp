// A LazyOrm built without Oven has no execution API and needs no Oven headers.
#include "JoinMariadb.h"
#include "JoinPostgre.h"
#include "JoinSqlite.h"
#include "LazyOrm.h"
#include <catch2/catch_all.hpp>

#if !defined(LAZYORM_WITH_OVEN)
template <class Query>
concept Executable = requires(Query query) { query.isRunning(); };
static_assert(!Executable<LazyOrm::LazyOrm>);
static_assert(!Executable<LazyOrm::MariadbLazy>);
static_assert(!Executable<LazyOrm::PostgreLazy>);
static_assert(!Executable<LazyOrm::SqliteLazy>);
static_assert(!Executable<LazyOrm::JoinMariadb>);
static_assert(!Executable<LazyOrm::JoinPostgre>);
static_assert(!Executable<LazyOrm::JoinSqlite>);
#if __has_include(<oven/Oven.h>) && defined(LAZYORM_EXPECT_NO_OVEN_HEADERS)
#error "Oven headers are visible to a standalone LazyOrm consumer"
#endif
#endif

TEST_CASE("build configuration is recorded in the headers", "[build]")
{
    SUCCEED();
}
