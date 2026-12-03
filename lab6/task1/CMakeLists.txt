cmake_minimum_required(VERSION 3.10)
project(GigapixelEditor)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Boost REQUIRED)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/Editor
    ${CMAKE_CURRENT_SOURCE_DIR}/TileCache
    ${Boost_INCLUDE_DIRS}
    ${SDL2_INCLUDE_DIRS}
)

add_executable(editor
    main.cpp
    Editor/Editor.cpp
    TileCache/TileCache.cpp
)

target_link_libraries(editor
    ${SDL2_LIBRARIES}
    ${Boost_LIBRARIES}
)