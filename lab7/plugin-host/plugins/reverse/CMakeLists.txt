add_library(plugin_reverse MODULE reverse.cpp)

set_target_properties(plugin_reverse PROPERTIES
    PREFIX ""
    CXX_VISIBILITY_PRESET hidden
)

target_include_directories(plugin_reverse PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)