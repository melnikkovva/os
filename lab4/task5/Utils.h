#pragma once
#include <boost/context/fiber.hpp>

enum class ThreadState { READY, RUNNING, FINISHED };

struct ThreadContext
{
    size_t id;
    ThreadState state = ThreadState::READY;
    boost::context::fiber fiber;  
    boost::context::fiber schedFiber; 
};

inline thread_local ThreadContext* currentThread = nullptr;

inline void Yield()
{
    if (!currentThread) return;

    ThreadContext* self = currentThread;
    self->schedFiber = std::move(self->schedFiber).resume();
}