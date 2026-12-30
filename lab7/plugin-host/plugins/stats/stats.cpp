#include "PluginApi.h"
#include <string>
#include <fstream>
#include <sstream>
#include <cstring>
#include <cstdlib>

extern "C" PLUGIN_EXPORT int plugin_get_version(void) 
{
    return PLUGIN_ABI_VERSION;
}

extern "C" PLUGIN_EXPORT PluginInfo plugin_get_info(void) 
{
    PluginInfo info;
    info.id = "stats";
    info.name = "File Statistics";
    info.description = "Analyzes text file";
    info.abi_version = PLUGIN_ABI_VERSION;
    return info;
}

extern "C" PLUGIN_EXPORT PluginResult plugin_execute(int argc, const char** argv) 
{
    PluginResult result;
    result.error_code = 1;

    if (argc < 2) 
    {
        result.message = "Error: Missing file path argument.";
        return result;
    }

    const char* filepath = argv[1];
    std::ifstream file(filepath, std::ios::ate | std::ios::binary);

    if (!file.is_open()) 
    {
        std::string err = "Error: Cannot open file";
        result.message = strdup(err.c_str()); 
        return result;
    }

    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    int lines = 0;
    int words = 0;
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    
    std::istringstream iss(content);
    std::string word;
    while (iss >> word) 
    {
        words++;
    }
    
    for (char c : content) 
    {
        if (c == '\n') lines++;
    }
    if (!content.empty() && content.back() != '\n') 
    {
        lines++;
    }

    std::ostringstream oss;
    oss << "File: " << filepath << "\n"
        << "Size: " << size << " bytes\n"
        << "Lines: " << lines << "\n"
        << "Words: " << words;

    result.error_code = 0; 
    result.message = strdup(oss.str().c_str());

    return result;
}

extern "C" PLUGIN_EXPORT void plugin_free_string(const char* str) 
{
    free(const_cast<char*>(str));
}