cmake_minimum_required(VERSION 3.10)
project(InMemoryKeyValueDatabase CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Strict warning flags enforced per ProSensia hygiene audit requirements.
add_compile_options(-Wall -Wextra -Werror)

add_executable(kvdb src/main.cpp)
