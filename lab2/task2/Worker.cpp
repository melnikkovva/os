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

void Worker::RegisterSignal(int signalNumber, void (*signalHandler)(int))
{
    struct sigaction signalAction{};
    signalAction.sa_handler = signalHandler;
    sigemptyset(&signalAction.sa_mask);
    signalAction.sa_flags = SA_RESTART;

    if (sigaction(signalNumber, &signalAction, nullptr) < 0)
    {
        throw std::system_error(errno, std::generic_category(), "Failed to set signal handler");
    }
}

void Worker::SetupSignalHandlers()
{
    RegisterSignal(SIGUSR1, Worker::HandleSigUsr1);
    RegisterSignal(SIGTERM, Worker::HandleSigTerm);
}

void Worker::PrintStatusIfRequested(std::size_t iterations) const
{
    if (!m_statusRequested) return;
    m_statusRequested = 0;
    std::cout << "Worker " << getpid() << ": iterations=" << iterations << std::endl;
}

void Worker::Run() // выяснить что будет при создании двух экземпляров воркер
{
    SetupSignalHandlers();

    pid_t myPid = getpid();
    std::size_t iterations = 0;

    while (!m_stopRequested) // оптимизировать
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