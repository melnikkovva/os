#pragma once

#include <csignal>
#include <cstddef>

class Worker //странно без состояния объекта
{
public:
    void Run();

private:
    static void HandleSigUsr1(int);
    static void HandleSigTerm(int);
    void RegisterSignal(int signalNumber, void (*signalHandler)(int));//нестатический - странно
    void SetupSignalHandlers();
    void PrintStatusIfRequested(std::size_t iterations) const;

    static volatile sig_atomic_t m_statusRequested;
    static volatile sig_atomic_t m_stopRequested;
};