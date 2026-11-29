#include <iostream>
#include "./Sheduler/Sheduler.h"
#include <chrono>
#include <thread>

void TaskA() 
{
    for (int i = 1; i <= 3; ++i) 
    {
        std::cout << "A" << i << '\n';
        Yield();
    }
}

void TaskB() 
{
    for (int i = 1; i <= 2; ++i) 
    {
        std::cout << "B" << i << '\n';
        std::this_thread::sleep_for(std::chrono::seconds(2));
        Yield();
    }
}

void TaskC()
{
    for (int i = 1; i <= 4; ++i)
    {
        std::cout << "C" << i << '\n';
        Yield();
    }
}

int main()
{
    Sheduler sheduler;
    sheduler.Spawn(TaskA);
    sheduler.Spawn(TaskB);
    sheduler.Spawn(TaskC);
    
    sheduler.Run();
}