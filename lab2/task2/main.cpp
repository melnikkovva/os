#include "Worker.h"
#include "ProcessController.h"
#include <iostream>
#include <unistd.h>
#include <cstdio>
#include <stdexcept>

int main() 
{
    pid_t childPid = fork();

    if (childPid < 0) 
    {
        throw std::runtime_error("fork failed");// обернуть в трай кетч
    }
    else if (childPid == 0) 
    {
        Worker childWorker;
        childWorker.Run();
    } 
    else 
    {
        ProcessController mainController(childPid);
        mainController.Run();
    }
}