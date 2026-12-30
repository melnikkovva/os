#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define PLUGIN_EXPORT __attribute__((visibility("default")))

#define PLUGIN_ABI_VERSION 1

typedef struct {
    const char* id;   
    const char* name;  
    const char* description; 
    int abi_version;   
} PluginInfo;

typedef struct {
    int error_code;    
    const char* message;   
} PluginResult;

typedef PluginInfo (*plugin_get_info_func)(void);
typedef int (*plugin_get_version_func)(void);
typedef PluginResult (*plugin_execute_func)(int argc, const char** argv);
typedef void (*plugin_free_string_func)(const char* str);

#ifdef __cplusplus
}
#endif