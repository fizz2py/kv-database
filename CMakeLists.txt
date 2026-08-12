cmake_minimum_required(VERSION 3.15)
project(InMemoryKeyValueDatabase CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


add_compile_options(-Wall -Wextra -Werror)


add_library(kvdb_lib src/key_value_store.cpp)
target_include_directories(kvdb_lib PUBLIC ${CMAKE_SOURCE_DIR}/include)


add_executable(kvdb src/main.cpp)
target_link_libraries(kvdb PRIVATE kvdb_lib)


include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
)


set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest)

enable_testing()

add_executable(database_test_suite tests/test_key_value_store.cpp)
target_link_libraries(database_test_suite PRIVATE kvdb_lib GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(database_test_suite)
