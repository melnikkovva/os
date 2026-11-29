#pragma once
#include <boost/context/fiber.hpp>

enum class ThreadState { READY, RUNNING, FINISHED, BLOCKED };

using FiberId = unsigned int;

struct ThreadContext
{
    FiberId id;
    ThreadState state = ThreadState::READY;
    boost::context::fiber fiber;  
    boost::context::fiber schedFiber; 
};

inline thread_local ThreadContext* currentThread = nullptr;

inline void Yield()
{
    if (!currentThread) return;

    if (currentThread->state == ThreadState::RUNNING) 
    {
        currentThread->state = ThreadState::READY;
    }
    
    currentThread->schedFiber = std::move(currentThread->schedFiber).resume();
}