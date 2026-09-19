#include <iostream>
#include <unistd.h>
#include <sys/wait.h>
#include <string>



int main ()
{
    pid_t pid = fork();
    if (pid == 0)
    {
        std::cout << "Worker started with PID " << getpid() << std::endl;
    }

    int status;

    while (waitpid(-1, &status, 0))
    {
        std::string command;
        getline(std::cin, command);
        if (command == "status")
        {
            GetStatus(pid);
        }
        else if (command == "pause")
        {
            PauseProcess(pid);
        }
        else if (command == "stop")
        {
            StopProcess(pid);
        }
        else if (command == "resume")
        {
            ResumeProcess(pid);
        }
    }
}