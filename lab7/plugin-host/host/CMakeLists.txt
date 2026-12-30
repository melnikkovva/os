add_executable(plugin-host main.cpp)

target_include_directories(plugin-host PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(plugin-host PRIVATE ${CMAKE_DL_LIBS})