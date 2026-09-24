cmake_minimum_required(VERSION 3.10)

project(process_controller
        VERSION 1.0
        LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_executable(process-controller
    main.cpp
    ProcessController.cpp
    Worker.cpp
)

target_sources(process-controller PRIVATE
    ProcessController.h
    Worker.h
)

target_include_directories(process-controller PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if (UNIX AND NOT APPLE)
endif()