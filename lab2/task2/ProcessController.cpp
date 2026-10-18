#include "ProcessController.h"
#include <iostream>
#include <string>
#include <csignal>
#include <unistd.h>
#include <sys/wait.h>
#include <cerrno>
#include <stdexcept>

ProcessController::ProcessController(pid_t workerPid) : m_workerPid(workerPid) {}

void ProcessController::Run() 
{
    std::cout << "Worker started with PID " << m_workerPid << "\n" << std::endl;

    std::string userCommand;
    while (true) 
    {
        std::cout << "> ";
        if (!std::getline(std::cin, userCommand)) break;
        if (userCommand.empty()) continue;

        if (userCommand == "status") 
        {
            SendSignal(SIGUSR1);
            SendSignal(SIGUSR1);
            SendSignal(SIGUSR1);
        } 
        else if (userCommand == "pause") 
        {
            if (SendSignal(SIGSTOP)) 
            {
                std::cout << "Worker " << m_workerPid << " paused" << std::endl;
            }
        } 
        else if (userCommand == "resume") 
        {
            if (SendSignal(SIGCONT)) 
            {
                std::cout << "Worker " << m_workerPid << " resumed" << std::endl;
            }
        } 
        else if (userCommand == "stop") 
        {
            if (SendSignal(SIGTERM)) 
            {
                WaitChild();
                break;
            }
        } 
        else 
        {
            std::cout << "Unknown command: " << userCommand << std::endl;
        }

        if (IsWorkerDead()) break;
    }
}

bool ProcessController::SendSignal(int sigNum) 
{
    if (kill(m_workerPid, sigNum) == -1) 
    {
        throw std::out_of_range("Worker process no longer exist");
        return false;
    }
    return true;
}

bool ProcessController::IsWorkerDead() 
{
    int processStatus;
    pid_t waitResult = waitpid(m_workerPid, &processStatus, WNOHANG);
    if (waitResult == m_workerPid) 
    {
        std::cout << "\nWorker " << m_workerPid << " died." << std::endl;
        return true;
    }
    return false;
}

void ProcessController::WaitChild() 
{
    int processStatus;
    while (true) 
    {
        pid_t waitResult = waitpid(m_workerPid, &processStatus, 0);
        if (waitResult == -1 && errno == EINTR) 
        {
            continue;
        }
        if (WIFEXITED(processStatus)) 
        {
            std::cout << "Worker " << m_workerPid << " exited" << std::endl;
        } 
        else if (WIFSIGNALED(processStatus)) 
        {
            std::cout << "Worker " << m_workerPid << " killed by signal " << WTERMSIG(processStatus) << std::endl;
        }
        break;
    }
}