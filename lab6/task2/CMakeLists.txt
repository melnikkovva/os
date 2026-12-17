cmake_minimum_required(VERSION 3.14)
project(task2_tests)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.5.2 
)

FetchContent_MakeAvailable(Catch2)

add_executable(task2_tests
    MyOS/MyOS.cpp
    PhysicalMemory/PhysicalMemory.cpp
    VirtualMemory/SwapManager.cpp
    VirtualMemory/VirtualMemory.cpp
    VirtualMemory/VMContext.cpp
    TestOS.cpp
    Tests.cpp
)

target_include_directories(task2_tests PRIVATE
    MyOS
    PhysicalMemory
    VirtualMemory
    . 
)

target_link_libraries(task2_tests PRIVATE Catch2::Catch2WithMain)
