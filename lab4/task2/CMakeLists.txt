cmake_minimum_required(VERSION 3.16)
project(threadpool CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)
find_package(Catch2 3 REQUIRED)

add_executable(threadpool_tests ThreadPoolTests.cpp)
target_link_libraries(threadpool_tests PRIVATE Catch2::Catch2WithMain Threads::Threads)

enable_testing()
add_test(NAME threadpool_tests COMMAND threadpool_tests)