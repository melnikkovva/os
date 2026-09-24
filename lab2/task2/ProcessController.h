#pragma once
#include <sys/types.h>

class ProcessController
{
public:
    explicit ProcessController(pid_t workerPid);
    void RunInteractiveLoop();

private:
    pid_t m_workerPid;

    bool SendSignal(int sigNum);
    bool IsWorkerDead();
    void WaitChild();
};