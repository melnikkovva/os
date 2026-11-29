#pragma once
#include "../Sheduler/Sheduler.h" 
#include <deque>
#include <optional>
#include <cassert>

class FiberMutex {
public:
    explicit FiberMutex(Sheduler& scheduler) : m_scheduler(scheduler) {}

    FiberMutex(const FiberMutex&) = delete;
    FiberMutex& operator=(const FiberMutex&) = delete;

    void lock() 
    {
        FiberId current = m_scheduler.CurrentFiber();
        
        if (!m_owner.has_value()) 
        {
            m_owner = current;
            return;
        }
        
        assert(m_owner.value() != current && "Recursive lock is not supported");

        m_q.push_back(current);
        m_scheduler.BlockCurrent();
        
        assert(m_owner.value() == current && "Woke up but mutex owner mismatch!");
    }

    bool try_lock() 
    {
        FiberId current = m_scheduler.CurrentFiber();
        if (!m_owner.has_value()) 
        {
            m_owner = current;
            return true;
        }
        return false; 
    }

    void unlock() 
    {
        FiberId current = m_scheduler.CurrentFiber();
        
        assert(m_owner.has_value() && m_owner.value() == current && "Unlocking a mutex not owned by current fiber");

        if (!m_q.empty()) 
        {
            FiberId next_owner = m_q.front();
            m_q.pop_front();
            m_owner = next_owner;
            
            m_scheduler.Wake(next_owner);
        } 
        else 
        {
            m_owner.reset();
        }
    }

private:
    Sheduler& m_scheduler;
    std::deque<FiberId> m_q;
    std::optional<FiberId> m_owner;
};