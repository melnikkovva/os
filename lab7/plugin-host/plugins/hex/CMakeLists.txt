add_library(plugin_hex MODULE hex.cpp)

set_target_properties(plugin_hex PROPERTIES
    PREFIX ""
    CXX_VISIBILITY_PRESET hidden
)

target_include_directories(plugin_hex PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)