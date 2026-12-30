#include "PathUtils.h"
#include "PluginLoader.h"
#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <algorithm>

void ExecuteCommand(const std::vector<std::string>& args, const std::vector<std::unique_ptr<LoadedPlugin>>& plugins) 
{
    if (args.empty()) return;

    if (args[0] == "list")
     {
        std::cout << "Available plugins:" << std::endl;
        for (const auto& p : plugins) 
        {
            std::cout << "  " << p->info.id << "\t" << p->info.description << std::endl;
        }
        return;
    }

    if (args[0] == "run" && args.size() >= 2) 
    {
        const std::string& pluginId = args[1];
        
        auto it = std::find_if(plugins.begin(), plugins.end(), 
            [&](const auto& p) { return std::strcmp(p->info.id, pluginId.c_str()) == 0; });

        if (it == plugins.end()) 
        {
            std::cerr << "Error: Unknown plugin '" << pluginId << "'" << std::endl;
            return;
        }

        std::vector<const char*> cArgs;
        for (size_t i = 1; i < args.size(); ++i) 
        {
            cArgs.push_back(args[i].c_str());
        }

        PluginResult res = (*it)->execute(cArgs.size(), cArgs.data());
        
        if (res.message) 
        {
            std::cout << res.message << std::endl;
            
            if ((*it)->freeString) 
            {
                (*it)->freeString(res.message);
            }
        }
        return;
    }

    std::cerr << "Unknown command." << std::endl;
}

int main(int argc, char* argv[]) 
{
    try 
    {
        std::string pluginsDir = (argc > 1 && std::string(argv[1]).find("plugins") != std::string::npos) 
                                 ? argv[1] : GetPluginsDirectory();
        
        std::cout << "Loading plugins from: " << pluginsDir << std::endl;
        auto plugins = LoadAllPlugins(pluginsDir);
        std::cout << "Successfully loaded " << plugins.size() << " plugins." << std::endl;

        if (argc > 1 && std::string(argv[1]) != "plugins") 
        {
            std::vector<std::string> cli_args;
            for (int i = 1; i < argc; ++i) 
            {
                cli_args.push_back(argv[i]);
            }
            ExecuteCommand(cli_args, plugins);
            return 0; 
        }

        std::string line;
        while (std::cout << "> " && std::getline(std::cin, line)) 
        {
            if (line == "e" || line == "q") 
            {
                break;
            }
            if (line.empty()) continue;

            std::vector<std::string> args;
            std::string current;
            for (char c : line) 
            {
                if (c == ' ') 
                {
                    if (!current.empty()) 
                    {
                        args.push_back(current);
                        current.clear();
                    }
                } 
                else 
                {
                    current += c;
                }
            }
            if (!current.empty()) 
            {
                args.push_back(current);
            }

            ExecuteCommand(args, plugins);
        }

    } 
    catch (const std::exception& e) 
    {
        std::cerr << "Error " << e.what() << std::endl;
        return 1;
    }

    return 0;
}