cmake_minimum_required(VERSION 3.15)

project(lazy-orm-tests LANGUAGES CXX)


Include(FetchContent)
FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        v3.3.1 # or a later release
)
FetchContent_MakeAvailable(Catch2)

file(GLOB_RECURSE CppFiles RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
if(NOT LAZYORM_WITH_OVEN)
    list(FILTER CppFiles EXCLUDE REGEX "^oven/")
endif()

include(CTest)
list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
include(Catch)

foreach(each_file ${CppFiles})
    string(REPLACE ".cpp" "" EACH_NAME ${each_file})
    string(REPLACE "/" "_" EACH_NAME ${EACH_NAME})
    add_executable(${EACH_NAME} ${each_file})
    target_compile_definitions(${EACH_NAME} PRIVATE $<$<CONFIG:Debug>:DEBUG_MODE>)
    target_link_libraries(${EACH_NAME} PRIVATE lazyorm Catch2::Catch2WithMain)
    if(LAZYORM_COVERAGE)
        target_compile_options(${EACH_NAME} PRIVATE --coverage)
        target_link_options(${EACH_NAME} PRIVATE --coverage)
    endif()
    catch_discover_tests(${EACH_NAME})
endforeach()

if(NOT CMAKE_CROSSCOMPILING AND EXISTS "${lazyorm_SOURCE_DIR}/lazy-variant/CMakeLists.txt")
    add_test(NAME lazyorm.package COMMAND "${CMAKE_COMMAND}"
        "-DSOURCE=${lazyorm_SOURCE_DIR}" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/package-$<CONFIG>"
        "-DGENERATOR=${CMAKE_GENERATOR}" "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}" "-DCOMPILER=${CMAKE_CXX_COMPILER}"
        "-DCONFIG=$<CONFIG>" -P "${CMAKE_CURRENT_SOURCE_DIR}/package/check.cmake")
    add_test(NAME lazyorm.package.shared COMMAND "${CMAKE_COMMAND}"
        "-DSOURCE=${lazyorm_SOURCE_DIR}" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/package-shared-$<CONFIG>"
        "-DGENERATOR=${CMAKE_GENERATOR}" "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}" "-DCOMPILER=${CMAKE_CXX_COMPILER}"
        "-DCONFIG=$<CONFIG>" "-DSHARED_LIBS=ON" -P "${CMAKE_CURRENT_SOURCE_DIR}/package/check.cmake")
endif()

# Every public header compiles on its own.
set(header_units)
foreach(header IN LISTS LazyORM_HEADERS)
    get_filename_component(header_name "${header}" NAME)
    set(unit "${CMAKE_CURRENT_BINARY_DIR}/headers/${header_name}.cpp")
    file(GENERATE OUTPUT "${unit}" CONTENT "#include \"${header_name}\"\n")
    list(APPEND header_units "${unit}")
endforeach()
add_library(lazyorm_header_check OBJECT ${header_units})
target_link_libraries(lazyorm_header_check PRIVATE lazyorm)

if(NOT LAZYORM_WITH_OVEN)
    target_compile_definitions(standalone_contract PRIVATE LAZYORM_EXPECT_NO_OVEN_HEADERS)

    # Enabling the option without Oven is a configuration error.
    add_test(NAME lazyorm.oven.missing COMMAND "${CMAKE_COMMAND}"
        -S "${lazyorm_SOURCE_DIR}" -B "${CMAKE_CURRENT_BINARY_DIR}/oven-missing"
        -G "${CMAKE_GENERATOR}" "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
        -DLAZYORM_WITH_OVEN=ON)
    set_tests_properties(lazyorm.oven.missing PROPERTIES
        PASS_REGULAR_EXPRESSION "no `LazyOrmOven::oven` target exists")

    # A consumer cannot switch the class layout on by itself.
    add_library(lazyorm_layout_mismatch OBJECT EXCLUDE_FROM_ALL
        "${CMAKE_CURRENT_BINARY_DIR}/headers/LazyOrm.h.cpp")
    target_link_libraries(lazyorm_layout_mismatch PRIVATE lazyorm)
    target_compile_definitions(lazyorm_layout_mismatch PRIVATE LAZYORM_WITH_OVEN=1)
    add_test(NAME lazyorm.oven.layout_mismatch COMMAND "${CMAKE_COMMAND}"
        --build "${CMAKE_BINARY_DIR}" --target lazyorm_layout_mismatch --config $<CONFIG>)
    set_tests_properties(lazyorm.oven.layout_mismatch PROPERTIES
        PASS_REGULAR_EXPRESSION "was built without Oven")
endif()
