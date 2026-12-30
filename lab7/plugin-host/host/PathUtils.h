#pragma once
#include <string>
#include <stdexcept>
#include <unistd.h>
#include <limits.h>
#include <libgen.h>
#include <string.h>

inline std::string GetExecutablePath() 
{
    char buffer[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (len == -1) 
    {
        throw std::runtime_error("Failed to determine executable path");
    }
    buffer[len] = '\0';
    return std::string(buffer);
}

inline std::string GetExecutableDirectory() 
{
    std::string path = GetExecutablePath();
    char* pathCopy = strdup(path.c_str());
    std::string dir = dirname(pathCopy);
    free(pathCopy);
    return dir;
}

inline std::string GetPluginsDirectory() 
{
    return GetExecutableDirectory() + "/plugins";
}