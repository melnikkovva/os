#pragma once
#include "PluginApi.h"
#include "DynamicLibrary.h"
#include <string>
#include <vector>
#include <memory>
#include <iostream>
#include <dirent.h>
#include <cstring>
#include <algorithm>

struct LoadedPlugin 
{
    std::unique_ptr<DynamicLibrary> library;
    PluginInfo info;
    plugin_execute_func execute;
    plugin_free_string_func freeString;
};

std::unique_ptr<LoadedPlugin> LoadPlugin(const std::string& path) 
{
    std::unique_ptr<DynamicLibrary> lib;
    try 
    {
        lib = std::make_unique<DynamicLibrary>(path);
    } 
    catch (const std::exception& e) 
    {
        std::cerr << "Error:" << e.what() << std::endl;
        return nullptr;
    }

    auto getVersion = reinterpret_cast<plugin_get_version_func>(lib->GetFunction("plugin_get_version"));
    auto getInfo = reinterpret_cast<plugin_get_info_func>(lib->GetFunction("plugin_get_info"));
    auto execute = reinterpret_cast<plugin_execute_func>(lib->GetFunction("plugin_execute"));
    auto freeStr = reinterpret_cast<plugin_free_string_func>(lib->GetFunction("plugin_free_string"));

    if (!getVersion || !getInfo || !execute) 
    {
        std::cerr << "Plugin '" << path << "' is missing required exported functions." << std::endl;
        return nullptr;
    }

    int version = getVersion();
    if (version != PLUGIN_ABI_VERSION) 
    {
        std::cerr << "Plugin '" << path
                  << "' has incompatible ABI version " << version
                  << " (expected " << PLUGIN_ABI_VERSION << ")" << std::endl;
        return nullptr;
    }

    PluginInfo info = getInfo();
    if (!info.id || !info.name || !info.description) 
    {
        std::cerr << "Plugin '" << path << "' returned null in PluginInfo fields." << std::endl;
        return nullptr;
    }

    auto loaded = std::make_unique<LoadedPlugin>();
    loaded->library = std::move(lib);
    loaded->info = info;
    loaded->execute = execute;
    loaded->freeString = freeStr;
    return loaded;
}

std::vector<std::unique_ptr<LoadedPlugin>> LoadAllPlugins(const std::string& pluginsDir) 
{
    std::vector<std::unique_ptr<LoadedPlugin>> plugins;

    DIR* dir = opendir(pluginsDir.c_str());
    if (!dir) 
    {
        std::cerr << "Cannot open plugins directory: " << pluginsDir << std::endl;
        return plugins;
    }

    std::vector<std::string> paths;
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) 
    {
        std::string name = entry->d_name;
        if (name.size() > 3 && name.substr(name.size() - 3) == ".so") 
        {
            paths.push_back(pluginsDir + "/" + name);
        }
    }
    closedir(dir);

    std::sort(paths.begin(), paths.end());

    for (const auto& path : paths) 
    {
        auto plugin = LoadPlugin(path);
        if (!plugin) continue;

        bool duplicate = std::any_of(plugins.begin(), plugins.end(),
            [&](const auto& p) { return std::strcmp(p->info.id, plugin->info.id) == 0; });

        if (duplicate) 
        {
            std::cerr << "Plugin with id '" << plugin->info.id
                      << "' already loaded." << path << std::endl;
            continue;
        }

        plugins.push_back(std::move(plugin));
    }

    return plugins;
}