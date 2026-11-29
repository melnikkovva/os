#pragma once
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <vector>

class ThreadPool
{
public:
    using Task = std::function<void()>;

    explicit ThreadPool(unsigned numThreads)
    {
        if (numThreads == 0)
        {
            numThreads = 1; 
        }
        for (unsigned i = 0; i < numThreads; ++i)
        {
            m_threads.emplace_back(&ThreadPool::WorkerLoop, this);
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    ~ThreadPool()
    {
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_doneCv.wait(lock, [this]()
            {
                return m_tasks.empty() && m_runningTasks == 0;
            });
            m_stop = true;
        }
        m_doneCv.notify_all();

        for (std::thread& thread : m_threads)
        {
            thread.join();
        }
    }

    void Dispatch(Task task)
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_stop)
            {
                throw std::runtime_error("ThreadPool is stopped");
            }
            m_tasks.push(std::move(task));
        }
        m_doneCv.notify_one();
    }

private:
    void WorkerLoop()
    {
        while (true)
        {
            Task task;

            {
                std::unique_lock<std::mutex> lock(m_mutex);
                m_doneCv.wait(lock, [this]()
                {
                    return m_stop || !m_tasks.empty();
                });

                if (m_tasks.empty())
                {
                    return;
                }

                task = std::move(m_tasks.front());
                m_tasks.pop();
                ++m_runningTasks;
            }

            try
            {
                task();
            }
            catch (std::exception e)
            {
                throw e.what();
            }

            {
                std::lock_guard<std::mutex> lock(m_mutex);
                --m_runningTasks;
                if (m_tasks.empty() && m_runningTasks == 0)
                {
                    m_doneCv.notify_all();
                }
            }
        }
    }

    std::vector<std::thread> m_threads;
    std::queue<Task> m_tasks;
    std::mutex m_mutex;
    std::condition_variable m_doneCv;
    unsigned m_runningTasks = 0;
    bool m_stop = false;
};