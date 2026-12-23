cmake_minimum_required(VERSION 3.15)
project(lazyorm VERSION 1.2.0 LANGUAGES CXX)

include(GNUInstallDirs)

set(LAZYORM_BUNDLED_VARIANT OFF)
if(NOT TARGET lazyvariant::lazyvariant AND NOT TARGET lazyvariant)
    find_package(lazyvariant CONFIG QUIET)
    if(lazyvariant_FOUND)
        message(STATUS "Using installed lazyvariant ${lazyvariant_VERSION}")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/lazy-variant/CMakeLists.txt")
        message(STATUS "lazyvariant not found; using bundled lazy-variant")
        set(LAZYORM_BUNDLED_VARIANT ON)
        add_subdirectory(lazy-variant _lazyvariant_submodule)
        target_compile_definitions(lazyvariant PRIVATE $<$<CONFIG:Debug>:DEBUG_MODE>)
    else()
        message(FATAL_ERROR "lazyvariant not found. Install it and set lazyvariant_DIR or provide the submodule.")
    endif()
endif()

if(NOT TARGET lazyvariant::lazyvariant)
    if(TARGET lazyvariant)
        add_library(lazyvariant::lazyvariant ALIAS lazyvariant)
    else()
        message(FATAL_ERROR "lazyvariant target is unavailable")
    endif()
endif()

# Standalone lazyvariant 1.3.1 can export /LazyVariant before GNUInstallDirs
# is loaded. Its config separately validates the actual installed directory.
get_target_property(_variant_includes lazyvariant::lazyvariant INTERFACE_INCLUDE_DIRECTORIES)
if(_variant_includes STREQUAL "/LazyVariant" AND EXISTS "${lazyvariant_INCLUDE_DIRS}/DbVariant.h")
    set_property(TARGET lazyvariant::lazyvariant PROPERTY INTERFACE_INCLUDE_DIRECTORIES "${lazyvariant_INCLUDE_DIRS}")
endif()

set(LazyORM_HEADERS
    include/WhereFilter.h
    include/WhereFilterPostgre.h
    include/HavingFilter.h
    include/FilterVariant.h
    include/ParameterizedQuery.h
    include/RawQueryHelper.h
    include/AbstractLazy.h
    include/FilteringAbstractLazy.h
    include/LazyOrm.h
    include/FilteringLazy.h
    include/JoinAbstract.h
    include/JoinMariadb.h
    include/JoinPostgre.h
    include/JoinSqlite.h

    include/MariadbLazy.h
    include/MariadbFilteringLazy.h

    include/SqliteLazy.h
    include/SqliteFilteringLazy.h

    include/PostgreLazy.h
    include/PostgreFilteringLazy.h

    include/Transaction.h
    include/TransactionMariadb.h
    include/TransactionPostgre.h
    include/TransactionSqlite.h
    include/LazyTransaction.h
)

add_library(lazyorm
    ${LazyORM_HEADERS}

    src/WhereFilter.cpp
    src/FilterVariant.cpp
    src/ParameterizedQuery.cpp
    src/RawQueryHelper.cpp
    src/WhereFilterPostgre.cpp
    src/LazyOrm.cpp
    src/FilteringLazy.cpp

    src/AbstractLazy.cpp
    src/FilteringAbstractLazy.cpp

    src/MariadbLazy.cpp
    src/MariadbFilteringLazy.cpp

    src/SqliteLazy.cpp
    src/SqliteFilteringLazy.cpp

    src/PostgreLazy.cpp
    src/PostgreFilteringLazy.cpp

    src/Transaction.cpp
    src/TransactionMariadb.cpp
    src/TransactionPostgre.cpp
    src/TransactionSqlite.cpp
    src/LazyTransaction.cpp

    include/JoinAbstract.h
    src/JoinAbstract.cpp
    include/JoinMariadb.h
    src/JoinMariadb.cpp
    include/JoinPostgre.h
    src/JoinPostgre.cpp
    include/JoinSqlite.h
    src/JoinSqlite.cpp
)

add_library(lazyorm::lazyorm ALIAS lazyorm)
target_link_libraries(lazyorm PUBLIC lazyvariant::lazyvariant)
target_compile_features(lazyorm PUBLIC cxx_std_20)
target_compile_definitions(lazyorm PRIVATE LazyOrm_LIBRARY
    lazy_orm_version="${PROJECT_VERSION}" $<$<CONFIG:Debug>:DEBUG_MODE>)

# -----------------------------------------------------------------------------
# Optional query execution through lazy-orm-oven (run(), OvenContext
# constructors). This project never locates, downloads or adds Oven: the
# enclosing build must provide the `lazy-orm-oven` target, as lazy-orm-oven's
# own top-level build does. The two static libraries reference each other.
# -----------------------------------------------------------------------------
option(LAZYORM_WITH_OVEN "Enable query execution through lazy-orm-oven" OFF)
# Recorded in a header because it changes the layout of the query classes.
set(LAZYORM_BUILT_WITH_OVEN ${LAZYORM_WITH_OVEN})
configure_file(include/LazyOrmBuildConfig.h.in generated/LazyOrmBuildConfig.h)
if(LAZYORM_WITH_OVEN)
    if(CMAKE_VERSION VERSION_LESS 3.19)
        message(FATAL_ERROR "LAZYORM_WITH_OVEN requires CMake 3.19 or newer")
    endif()
    get_target_property(_lazyorm_type lazyorm TYPE)
    if(NOT _lazyorm_type STREQUAL "STATIC_LIBRARY")
        message(FATAL_ERROR "LAZYORM_WITH_OVEN requires a static lazyorm library "
                            "(lazyorm and lazy-orm-oven reference each other)")
    endif()
    # Resolved at generate time, so Oven may be added before or after this.
    # The exported name in both trees. BUILD_INTERFACE: Oven's package exports
    # that target and links back to this one, so lazyormConfig.cmake adds the
    # installed usage requirement after loading both.
    target_link_libraries(lazyorm PUBLIC $<BUILD_INTERFACE:LazyOrmOven::oven>)
    function(_lazyorm_require_oven)
        if(NOT TARGET LazyOrmOven::oven)
            message(FATAL_ERROR "LAZYORM_WITH_OVEN is ON, but no `LazyOrmOven::oven` target exists. "
                "Configure lazy-orm-oven as the top-level project (it builds LazyOrm with the "
                "integration), or add it to your build with add_subdirectory().")
        endif()
    endfunction()
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _lazyorm_require_oven)
endif()

option(LAZYORM_COVERAGE "Enable compiler code coverage instrumentation (GCC/Clang)" OFF)
if(LAZYORM_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        message(FATAL_ERROR "LAZYORM_COVERAGE requires GCC or Clang")
    endif()
    target_compile_options(lazyorm PRIVATE --coverage)
    target_link_options(lazyorm PRIVATE --coverage)
endif()


option(orm_tests "build tests of lazy-orm-cpp" OFF)
if(orm_tests)
enable_testing()
add_subdirectory(tests)
endif(orm_tests)


set(LAZYORM_INSTALL_INCLUDEDIR "${CMAKE_INSTALL_INCLUDEDIR}/LazyOrm")
set(LAZYORM_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/lazyorm")
target_include_directories(lazyorm
    PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/generated>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    $<INSTALL_INTERFACE:${LAZYORM_INSTALL_INCLUDEDIR}>
)


set(_lazyorm_public_headers ${LazyORM_HEADERS}
    "${CMAKE_CURRENT_BINARY_DIR}/generated/LazyOrmBuildConfig.h")
if(LAZYORM_WITH_OVEN)
    list(APPEND _lazyorm_public_headers include/OvenExecutable.h)
endif()
string(JOIN ";" LazyORM_HEADERS_STRING ${_lazyorm_public_headers})
set_target_properties(lazyorm PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    PUBLIC_HEADER "${LazyORM_HEADERS_STRING}"
)

include(CMakePackageConfigHelpers)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/Config.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/lazyormConfig.cmake"
    INSTALL_DESTINATION "${LAZYORM_INSTALL_CMAKEDIR}"
    PATH_VARS LAZYORM_INSTALL_INCLUDEDIR
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/lazyormConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/lazyormConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/lazyormConfigVersion.cmake"
    DESTINATION "${LAZYORM_INSTALL_CMAKEDIR}")
install(TARGETS lazyorm
    EXPORT lazyormTargets
    PUBLIC_HEADER DESTINATION "${LAZYORM_INSTALL_INCLUDEDIR}"
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(EXPORT lazyormTargets
    FILE lazyormTargets.cmake
    NAMESPACE lazyorm::
    DESTINATION "${LAZYORM_INSTALL_CMAKEDIR}"
)
