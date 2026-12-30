#include "PluginApi.h"
#include <string>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstdlib>
#include <algorithm>
#include <string.h>
#include <vector>

extern "C" PLUGIN_EXPORT int plugin_get_version(void) 
{
    return PLUGIN_ABI_VERSION;
}

extern "C" PLUGIN_EXPORT PluginInfo plugin_get_info(void) 
{
    PluginInfo info;
    info.id = "hex";
    info.name = "Hexadecimal File Viewer";
    info.description = "Display file content in hex format";
    info.abi_version = PLUGIN_ABI_VERSION;
    return info;
}

extern "C" PLUGIN_EXPORT PluginResult plugin_execute(int argc, const char** argv) 
{
    PluginResult result;
    result.error_code = 1;

    if (argc < 2) 
    {
        result.message = strdup("Error: Missing file path argument.");
        return result;
    }

    const char* filepath = argv[1];
    std::ifstream file(filepath, std::ios::binary | std::ios::ate);

    if (!file.is_open()) 
    {
        std::string err = "Error: Cannot open file";
        result.message = strdup(err.c_str());
        return result;
    }

    std::streamsize fileSize = file.tellg();
    file.seekg(0, std::ios::beg);

    size_t limit = 64;
    if (argc >= 3) 
    {
        try 
        {
            limit = std::stoul(argv[2]);
        } 
        catch (...) 
        {
            result.message = strdup("Error: Invalid limit argument. Must be a number.");
            return result;
        }
    }

    size_t bytesToRead = std::min(static_cast<size_t>(fileSize), limit);
    std::vector<char> buffer(bytesToRead);
    file.read(buffer.data(), bytesToRead);

    std::ostringstream oss;
    oss << "Hex dump showing " << bytesToRead << " of " << fileSize << " bytes:\n";

    for (size_t i = 0; i < bytesToRead; i += 16) 
    {
        oss << std::hex << std::setw(4) << std::setfill('0') << i << "  ";
        
        for (size_t j = 0; j < 16; ++j) 
        {
            if (i + j < bytesToRead) 
            {
                oss << std::hex << std::setw(2) << std::setfill('0') 
                    << static_cast<int>(static_cast<unsigned char>(buffer[i + j])) << " ";
            } 
            else 
            {
                oss << "   ";
            }
            if (j == 7) oss << " "; 
        }
        
        oss << " |";
        
        for (size_t j = 0; j < 16; ++j) 
        {
            if (i + j < bytesToRead) 
            {
                char c = buffer[i + j];
                if (c >= 32 && c <= 126) 
                {
                    oss << c;
                } 
                else 
                {
                    oss << ".";
                }
            }
        }
        oss << "|\n";
    }

    result.error_code = 0;
    result.message = strdup(oss.str().c_str());
    return result;
}

extern "C" PLUGIN_EXPORT void plugin_free_string(const char* str) 
{
    free(const_cast<char*>(str));
}