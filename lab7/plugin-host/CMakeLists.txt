cmake_minimum_required(VERSION 3.15)
project(plugin_host_project LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins)

add_subdirectory(host)
add_subdirectory(plugins/stats)
add_subdirectory(plugins/hex)
add_subdirectory(plugins/reverse)