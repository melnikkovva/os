#include "Sheduler.h"

void Sheduler::Spawn(std::function<void()> f)
{
    auto tContext = std::make_unique<ThreadContext>();
    tContext->id = ++nextId;
    ThreadContext* tcPtr = tContext.get();

    tContext->fiber = boost::context::fiber(
        [f, tcPtr](boost::context::fiber&& sched)
        {
            tcPtr->schedFiber = std::move(sched);   
            f();
            tcPtr->state = ThreadState::FINISHED;
            return std::move(tcPtr->schedFiber);    
        });

    m_threads.push_back(std::move(tContext));
}

FiberId Sheduler::CurrentFiber() const 
{
    if (!currentThread) 
    {
        throw std::runtime_error("CurrentFiber called outside of a fiber context");
    }
    return currentThread->id;
}

void Sheduler::BlockCurrent() 
{
    if (!currentThread) return;
    currentThread->state = ThreadState::BLOCKED;
    currentThread->schedFiber = std::move(currentThread->schedFiber).resume();
}

void Sheduler::Wake(FiberId id) 
{
    for (auto& t : m_threads) 
    {
        if (t->id == id && t->state == ThreadState::BLOCKED) 
        {
            t->state = ThreadState::READY;
            return;
        }
    }
}


void Sheduler::Run()
{
    while (true)
    {
        ThreadContext* activeThread = nullptr;
        size_t totalThreads = m_threads.size();
        if (totalThreads == 0)
        {
            break;
        }

        for (size_t checked = 0; checked < totalThreads; ++checked) 
        {
            auto& t = m_threads[nextIndex % totalThreads];
            nextIndex = (nextIndex + 1) % totalThreads;
            
            if (t->state == ThreadState::READY) 
            {
                activeThread = t.get();
                break;
            }
        }

        if (!activeThread)
        {
            break;
        }

        activeThread->state = ThreadState::RUNNING;
        currentThread = activeThread;

        activeThread->fiber = std::move(activeThread->fiber).resume();
        currentThread = nullptr;
    }
}