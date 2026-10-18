cmake_minimum_required(VERSION 3.20)

project(mt_img_sim LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenCV REQUIRED)

add_executable(mt-img-sim main.cpp)

target_link_libraries(mt-img-sim PRIVATE ${OpenCV_LIBS})
target_include_directories(mt-img-sim PRIVATE ${OpenCV_INCLUDE_DIRS})

find_package(Threads REQUIRED)
target_link_libraries(mt-img-sim PRIVATE Threads::Threads)

if (MSVC)
    target_compile_options(mt-img-sim PRIVATE /W4 /permissive-)
else()
    target_compile_options(mt-img-sim PRIVATE -Wall -Wextra -Wpedantic)
endif()