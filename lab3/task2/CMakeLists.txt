cmake_minimum_required(VERSION 3.20)

project(thumbgen
    VERSION 1.0.0
    DESCRIPTION "Multithreaded thumbnail generator"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs)
find_package(Threads REQUIRED)

add_executable(thumbgen main.cpp)

target_link_libraries(thumbgen
    PRIVATE
        opencv_core
        opencv_imgproc
        opencv_imgcodecs
        Threads::Threads)

target_compile_features(thumbgen PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(thumbgen PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(thumbgen PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(GNUInstallDirs)
install(TARGETS thumbgen RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})