cmake_minimum_required(VERSION 3.14)
project(CooperativeRuntime)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Boost REQUIRED COMPONENTS context)

add_executable(runtime 
    main.cpp
    Sheduler/Sheduler.cpp
)

target_link_libraries(runtime PRIVATE Boost::context)