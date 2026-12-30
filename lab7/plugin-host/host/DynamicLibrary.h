#pragma once
#include <string>
#include <stdexcept>
#include <dlfcn.h>

class DynamicLibrary 
{
public:
    explicit DynamicLibrary(const std::string& path) 
    {
        dlerror();
        m_handle = dlopen(path.c_str(), RTLD_NOW);
        if (!m_handle) 
        {
            const char* err = dlerror();
            throw std::runtime_error("Failed to load library" + path + "': " + (err ? err : "unknown error"));
        }
    }

    ~DynamicLibrary() 
    {
        if (m_handle) 
        {
            dlclose(m_handle);
            m_handle = nullptr;
        }
    }

    DynamicLibrary(const DynamicLibrary&) = delete;
    DynamicLibrary& operator=(const DynamicLibrary&) = delete;

    DynamicLibrary(DynamicLibrary&& other) noexcept 
    {
        m_handle = other.m_handle;
        other.m_handle = nullptr;
    }


    DynamicLibrary& operator=(DynamicLibrary&& other) noexcept 
    {
        if (this != &other) 
        {
            if (m_handle) dlclose(m_handle);
            m_handle = other.m_handle;
            other.m_handle = nullptr;
        }
        return *this;
    }

    void* GetFunction(const char* name) const 
    {
        if (!m_handle) return nullptr;
        dlerror();
        return dlsym(m_handle, name);
    }

    bool IsLoaded() const noexcept 
    {
        return m_handle != nullptr;
    }

private:
    void* m_handle = nullptr;
};