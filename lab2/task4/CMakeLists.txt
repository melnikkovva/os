cmake_minimum_required(VERSION 3.16)

project(EventService LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra)
add_executable(event-service
    event-service.cpp
)
add_executable(event-send
    event-send.cpp
)