#pragma once

#include <csignal>
#include <cstddef>

class Worker 
{
public:
    void Run();

private:
    static void HandleSigUsr1(int);
    static void HandleSigTerm(int);
    void RegisterSignal(int signalNumber, void (*signalHandler)(int));
    void SetupSignalHandlers();
    void PrintStatusIfRequested(std::size_t iterations) const;

    static volatile sig_atomic_t m_statusRequested;
    static volatile sig_atomic_t m_stopRequested;
};