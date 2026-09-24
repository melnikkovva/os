#include "Worker.h"
#include <cerrno>
#include <cstddef>
#include <ctime>
#include <iostream>
#include <unistd.h>

volatile sig_atomic_t Worker::m_statusRequested = 0;
volatile sig_atomic_t Worker::m_stopRequested = 0;

void Worker::HandleSigUsr1(int) 
{ 
    m_statusRequested = 1; 
}

void Worker::HandleSigTerm(int) 
{ 
    m_stopRequested = 1; 
}

void Worker::SetupSignalHandlers()
{
    struct sigaction sa{};
    sa.sa_handler = Worker::HandleSigUsr1;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGUSR1, &sa, nullptr);

    struct sigaction sa2{};
    sa2.sa_handler = Worker::HandleSigTerm;
    sigemptyset(&sa2.sa_mask);
    sa2.sa_flags = 0;
    sigaction(SIGTERM, &sa2, nullptr);
}

void Worker::PrintStatusIfRequested(std::size_t iterations) const
{
    if (!m_statusRequested) return;
    m_statusRequested = 0;
    std::cout << "Worker " << getpid() << ": iterations=" << iterations << std::endl;
}

void Worker::Run()
{
    SetupSignalHandlers();

    pid_t myPid = getpid();
    std::size_t iterations = 0;

    while (!m_stopRequested) 
    {
        timespec req{1, 0};
        timespec rem{};

        while (nanosleep(&req, &rem) == -1) 
        {
            if (errno != EINTR) break;
            req = rem;                      
            if (m_stopRequested) break;      
            PrintStatusIfRequested(iterations);
        }

        if (m_stopRequested) break;

        ++iterations;
        std::cout << "Worker " << myPid << ": iteration " << iterations << std::endl;

        PrintStatusIfRequested(iterations);
    }

    std::cout << "Worker " << myPid << " is shutting down" << std::endl;
}