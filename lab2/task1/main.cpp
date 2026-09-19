#include <iostream>
#include <vector>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <stdexcept>

// ps -o pid,ppid,state,cmd -u $USER 

struct Process
{
    pid_t pid = 0;
    std::string name;
};

void CallSegfault()
{
    int *ptr = nullptr;
    *ptr = 10;
}

void MakeProcess(Process& process)
{
    std::cout.flush();
    pid_t pid = fork();

    if (pid < 0)
    {
        throw std::runtime_error("Failed to create a child process.");
    }
    else if (pid == 0)
    {
        if (process.name == "normal")
        {
            _exit(0);
        }
        else if (process.name == "exit-42")
        {
            _exit(42);
        }
        else if (process.name == "abort")
        {
            std::abort();
        }
        else if (process.name == "segfault")
        {
            CallSegfault();
        }
    }
    else 
    {
        process.pid = pid;
    }
}

int main() 
{
    std::vector<Process> processes = { {0, "normal"}, {0, "exit-42"}, {0, "abort"}, {0, "segfault"} };

    for (size_t i = 0; i <= 3; i++)
    {
        std::cout << "Starting task: " << processes[i].name << std::endl;
        MakeProcess(processes[i]);
    }

    std::cout << "Parent is waiting before waitpid()..." << std::endl;
    sleep(10); 

    for (std::size_t i = 0; i < processes.size(); ++i)
    {
        int status;
        pid_t completedPid;

        do {
            completedPid = waitpid(-1, &status, 0);
        } while (completedPid == -1);

        if (WIFEXITED(status))
        {
            int exitСode = WEXITSTATUS(status);
            std::cout << "Child " << completedPid << " exited with code " << exitСode << std::endl;
        }
        else if (WIFSIGNALED(status))
        {
            int signalNum = WTERMSIG(status); 
            const char* signalName = strsignal(signalNum);
            std::cout << "Child " << completedPid << " terminated by signal " 
                      << signalNum << " (" << (signalName ? signalName : "Unknown signal") << ")" << std::endl;
        }
    }

    std::cout << "All tasks completed" << std::endl;
}