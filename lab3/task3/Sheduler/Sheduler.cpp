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
            if (t->state != ThreadState::FINISHED)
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

        if (activeThread->state == ThreadState::RUNNING)
        {
            activeThread->state = ThreadState::READY;
        }
        currentThread = nullptr;
    }
}