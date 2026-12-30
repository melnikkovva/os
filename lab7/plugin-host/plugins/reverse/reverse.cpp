#include "PluginApi.h"
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstdlib>
#include <string.h>
#include <vector>

extern "C" PLUGIN_EXPORT int plugin_get_version(void) 
{
    return PLUGIN_ABI_VERSION;
}

extern "C" PLUGIN_EXPORT PluginInfo plugin_get_info(void) 
{
    PluginInfo info;
    info.id = "reverse";
    info.name = "Reverse Lines";
    info.description = "Prints file lines in reverse order";
    info.abi_version = PLUGIN_ABI_VERSION;
    return info;
}

extern "C" PLUGIN_EXPORT PluginResult plugin_execute(int argc, const char** argv) 
{
    PluginResult result;
    result.error_code = 1;

    if (argc < 2) 
    {
        result.message = strdup("Error: Missing file path.");
        return result;
    }

    const char* filepath = argv[1];
    std::ifstream file(filepath);

    if (!file.is_open()) 
    {
        std::string err = "Error: Cannot open file";
        result.message = strdup(err.c_str());
        return result;
    }

    std::vector<std::string> lines;
    std::string line;
    while (std::getline(file, line)) 
    {
        lines.push_back(line);
    }

    std::reverse(lines.begin(), lines.end());

    std::ostringstream oss;
    for (const auto& l : lines) 
    {
        oss << l << "\n";
    }

    result.error_code = 0;
    result.message = strdup(oss.str().c_str());
    return result;
}

extern "C" PLUGIN_EXPORT void plugin_free_string(const char* str) 
{
    free(const_cast<char*>(str));
}