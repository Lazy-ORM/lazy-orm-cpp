# Oven integration

LazyOrm is a standalone SQL builder. With `LAZYORM_WITH_OVEN=ON`,
[LazyOrm Oven](https://github.com/Lazy-ORM/lazy-orm-oven) can execute its query
objects directly. The default is `OFF`, which needs nothing from Oven.

## Building

LazyOrm never downloads or locates Oven; the enclosing build provides it. Build
from Oven, which includes LazyOrm as a submodule and turns the option on:

```bash
git clone --recurse-submodules https://github.com/Lazy-ORM/lazy-orm-oven.git
cd lazy-orm-oven
cmake -S . -B build && cmake --build build -j
```

In your own project, add Oven and link `lazyorm::lazyorm`:

```cmake
add_subdirectory(lazy-orm-oven)
target_link_libraries(app PRIVATE lazyorm::lazyorm)
```

Turning the option on without a `lazy-orm-oven` target is a configure error
(it needs CMake 3.19 or newer). After `cmake --install` of the combined build,
`find_package(lazyorm CONFIG REQUIRED)` finds both libraries.

## Running a query

```cpp
#include <oven/Oven.h>
#include "LazyOrm.h"

oven::Oven oven;
oven.initialize(config);   // see Oven's documentation

LazyOrm::LazyOrm query(oven.context());
query[LazyOrm::SELECT] = "users";
query << "name" << "age";

query.run([](const LazyOrm::Result &result) {
    // Exactly once, possibly on another thread.
});

LazyOrm::Result result = co_await query.run();   // inside a coroutine
```

`LazyOrm`, `MariadbLazy`, `PostgreLazy`, `SqliteLazy`, `JoinMariadb`, `JoinPostgre`,
and `JoinSqlite` all accept an `OvenContext` in their constructor or through
`setContext()`.

- The generic `LazyOrm` takes the dialect of the database it is routed to. The
  specific types keep theirs; a mismatch throws `oven::Error`.
- All tables of a join must route to one database.
- `run()` throws `oven::Error` if the query cannot be accepted. Database errors
  arrive in the `Result`.
- One object runs once at a time. SQL and parameters are captured by `run()`.
- A copy keeps the context and starts idle. Assignment takes the source's
  context, even an empty one, and keeps the target's running state.
- Contexts stop working after `Oven::shutdown()`, which waits for accepted
  queries.

## Build configuration

The option changes the layout of the query classes, so the generated
`LazyOrmBuildConfig.h` records it. Consumers get the matching setting
automatically; defining `LAZYORM_WITH_OVEN` against a library built without it
is a compile error. The combined libraries are static only.
