add_library(plugin_stats MODULE stats.cpp)

set_target_properties(plugin_stats PROPERTIES
    PREFIX ""                
    CXX_VISIBILITY_PRESET hidden  
)

target_include_directories(plugin_stats PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)