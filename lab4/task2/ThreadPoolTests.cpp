#include <catch2/catch_test_macros.hpp>
#include "ThreadPool.h"
#include <atomic>
#include <chrono>
#include <set>
#include <thread>
#include <vector>

TEST_CASE("all tasks are executed")
{
    std::atomic<int> counter = 0;
    {
        ThreadPool pool(4);
        for (int i = 0; i < 1000; ++i)
        {
            pool.Dispatch([&counter]() { ++counter; });
        }
    } 

    CHECK(counter == 1000);
}

TEST_CASE("destructor waits for slow tasks")
{
    std::atomic<bool> finished = false;
    {
        ThreadPool pool(2);
        pool.Dispatch([&finished]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            finished = true;
        });
    }

    CHECK(finished == true);
}

TEST_CASE("pool without tasks is destroyed normally")
{
    ThreadPool pool(3);
    SUCCEED();
}

TEST_CASE("zero threads is replaced by one")
{
    std::atomic<int> counter = 0;
    {
        ThreadPool pool(0);
        pool.Dispatch([&counter]() { ++counter; });
    }

    CHECK(counter == 1);
}

TEST_CASE("pool does not use more threads than requested")
{
    std::set<std::thread::id> ids;
    std::mutex idsMutex;
    {
        ThreadPool pool(3);
        for (int i = 0; i < 100; ++i)
        {
            pool.Dispatch([&]()
            {
                std::lock_guard<std::mutex> lock(idsMutex);
                ids.insert(std::this_thread::get_id());
            });
        }
    }

    CHECK(ids.size() <= 3);
    CHECK(ids.count(std::this_thread::get_id()) == 0);
}

TEST_CASE("one thread runs tasks in order")
{
    std::vector<int> order;
    {
        ThreadPool pool(1);
        for (int i = 0; i < 20; ++i)
        {
            pool.Dispatch([&order, i]() { order.push_back(i); });
        }
    }

    REQUIRE(order.size() == 20);
    for (int i = 0; i < 20; ++i)
    {
        CHECK(order[i] == i);
    }
}

TEST_CASE("dispatch from several threads")
{
    std::atomic<int> counter = 0;
    {
        ThreadPool pool(4);

        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t)
        {
            threads.emplace_back([&pool, &counter]()
            {
                for (int i = 0; i < 250; ++i)
                {
                    pool.Dispatch([&counter]() { ++counter; });
                }
            });
        }
        for (std::thread& thread : threads)
        {
            thread.join();
        }
    }

    CHECK(counter == 1000);
}

TEST_CASE("task can dispatch another task")
{
    std::atomic<int> counter = 0;
    {
        ThreadPool pool(2);
        pool.Dispatch([&pool, &counter]()
        {
            ++counter;
            pool.Dispatch([&pool, &counter]()
            {
                ++counter;
                pool.Dispatch([&counter]() { ++counter; });
            });
        });
    } 

    CHECK(counter == 3);
}

TEST_CASE("task can dispatch when pool has one thread")
{
    std::atomic<int> counter= 0;
    {
        ThreadPool pool(1);
        for (int i = 0; i < 10; ++i)
        {
            pool.Dispatch([&pool, &counter]()
            {
                pool.Dispatch([&counter]() { ++counter; });
            });
        }
    }

    CHECK(counter == 10);
}

TEST_CASE("exception in a task does not break the pool")
{
    std::atomic<int> counter = 0;
    {
        ThreadPool pool(2);
        pool.Dispatch([]() { throw std::runtime_error("6767 error here"); });
        pool.Dispatch([]() { throw 67; });
        for (int i = 0; i < 10; ++i)
        {
            pool.Dispatch([&counter]() { ++counter; });
        }
    }

    CHECK(counter == 10);
}