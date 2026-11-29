#pragma once
#include <vector>
#include <functional>
#include <memory>
#include "../Utils.h"

class Sheduler
{
public:
    void Spawn(std::function<void()> f);
    void Run();
    
    FiberId CurrentFiber() const;
    void BlockCurrent();
    void Wake(FiberId fiber);
private:
    std::vector<std::unique_ptr<ThreadContext>> m_threads;
    size_t nextIndex = 0;
    size_t nextId = 0;
};