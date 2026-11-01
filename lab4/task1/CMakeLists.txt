cmake_minimum_required(VERSION 3.16)
project(task1 CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Boost REQUIRED)      
find_package(Threads REQUIRED)
find_package(Catch2 3 REQUIRED)

add_executable(docsearch main.cpp)
target_include_directories(docsearch PRIVATE ${Boost_INCLUDE_DIRS})
target_link_libraries(docsearch PRIVATE Threads::Threads)

add_executable(docsearch_tests Test.cpp)
target_include_directories(docsearch_tests PRIVATE ${Boost_INCLUDE_DIRS})
target_link_libraries(docsearch_tests PRIVATE Catch2::Catch2WithMain Threads::Threads)

enable_testing()
add_test(NAME docsearch_tests COMMAND docsearch_tests)