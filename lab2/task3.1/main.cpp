#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <cstring>
#include <cerrno>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

std::vector<char*> MakeArgv(std::vector<std::string>& args)
{
    std::vector<char*> argv;

    for (std::string& arg : args)
    {
        argv.push_back(&arg[0]);
    }

    argv.push_back(nullptr);

    return argv;
}

bool CloseFd(int fd)
{
    if (close(fd) == -1)
    {
        int savedErrno = errno;
        std::cerr << "mini-shell: close: " << strerror(savedErrno) << '\n';
        return false;
    }

    return true;
}

bool WaitForProcess(pid_t pid, int& status)
{
    pid_t result;

    do
    {
        result = waitpid(pid, &status, 0);
    }
    while (result == -1 && errno == EINTR);
    std::cout << "Succes" << pid << std::endl;
    if (result == -1)
    {
        int savedErrno = errno;
        std::cerr << "mini-shell: waitpid: " << strerror(savedErrno) << '\n';
        return false;
    }

    return true;
}

void ReportStatus(pid_t pid, int status)
{
    if (WIFEXITED(status))
    {
        int exitCode = WEXITSTATUS(status);

        if (exitCode != 0)
        {
            std::cout << "Process " << pid << " exited with code " << exitCode << '\n';
        }
    }
    else if (WIFSIGNALED(status))
    {
        std::cout << "Process " << pid << " terminated by signal " << WTERMSIG(status) << '\n';
    }
}

void ExecuteCommand(std::vector<std::string>& args)
{
    if (args.empty())
    {
        return;
    }

    std::vector<char*> argv = MakeArgv(args);

    pid_t pid = fork();

    if (pid == -1)
    {
        perror("mini-shell: fork");
        return;
    }

    if (pid == 0)
    {
        execvp(argv[0], argv.data());
        int savedErrno = errno;
        std::cerr << "mini-shell: " << args[0] << ": " << strerror(savedErrno) << '\n';
        _exit(127);
    }

    int status;

    if (WaitForProcess(pid, status))
    {
        ReportStatus(pid, status);
    }
}

void ExecutePipeline(std::vector<std::vector<std::string>>& commands)
{
    size_t n = commands.size();

    if (n == 0)
    {
        std::cerr << "mini-shell: invalid pipeline\n";
        return;
    }

    std::vector<int> pipes(2 * (n - 1));

    for (size_t i = 0; i < n - 1; ++i)
    {
        int fd[2];

        if (pipe(fd) == -1)
        {
            int savedErrno = errno;
            std::cerr << "mini-shell: pipe: " << strerror(savedErrno) << '\n';

            for (int existingFd : pipes)
            {
                CloseFd(existingFd);
            }
            return;
        }

        pipes[2 * i] = fd[0];
        pipes[2 * i + 1] = fd[1];
    }

    std::vector<std::vector<char*>> argv;
    argv.reserve(n);

    for (auto& command : commands)
    {
        argv.push_back(MakeArgv(command));
    }

    std::vector<pid_t> pids;
    pids.reserve(n);

    for (size_t i = 0; i < n; ++i)
    {
        pid_t pid = fork();

        if (pid == -1)
        {
            int savedErrno = errno;
            std::cerr << "mini-shell: fork: " << strerror(savedErrno) << '\n';
            break;
        }

        if (pid == 0)
        {
            if (i > 0)
            {
                int readEnd = pipes[2 * (i - 1)];

                if (dup2(readEnd, STDIN_FILENO) == -1)
                {
                    int savedErrno = errno;
                    std::cerr << "mini-shell: dup2: " << strerror(savedErrno) << '\n';
                    _exit(127);
                }
            }

            if (i + 1 < n)
            {
                int writeEnd = pipes[2 * i + 1];

                if (dup2(writeEnd, STDOUT_FILENO) == -1)
                {
                    int savedErrno = errno;
                    std::cerr << "mini-shell: dup2: " << strerror(savedErrno) << '\n';
                    _exit(127);
                }
            }

            for (int fd : pipes)
            {
                close(fd);
            }

            execvp(argv[i][0], argv[i].data());
            int savedErrno = errno;
            std::cerr << "mini-shell: " << commands[i][0] << ": " << strerror(savedErrno) << '\n';
            _exit(127);
        }

        pids.push_back(pid);
    }

    for (int fd : pipes)
    {
        CloseFd(fd);
    }

    for (pid_t pid : pids)
    {
        int status;

        if (WaitForProcess(pid, status))
        {
            ReportStatus(pid, status);
        }
    }
}

bool ParsePipeline(const std::string& line, std::vector<std::vector<std::string>>& commands, bool& hasPipe)
{
    commands.clear();
    hasPipe = false;

    std::istringstream iss(line);
    std::string token;
    std::vector<std::string> currentCommand;

    while (iss >> token)
    {
        if (token == "|")
        {
            hasPipe = true;

            if (currentCommand.empty())
            {
                return false;
            }

            commands.push_back(currentCommand);
            currentCommand.clear();
        }
        else
        {
            currentCommand.push_back(token);
        }
    }

    if (currentCommand.empty())
    {
        return commands.empty() && !hasPipe;
    }

    commands.push_back(currentCommand);
    return true;
}

int main()
{
    std::string line;

    while (true)
    {
        std::cout << "> " << std::flush;

        if (!getline(std::cin, line))
        {
            break;
        }

        std::vector<std::vector<std::string>> commands;
        bool hasPipe = false;

        if (!ParsePipeline(line, commands, hasPipe) || commands.empty())
        {
            continue;
        }
        else if (!hasPipe && commands.size() == 1 && commands[0][0] == "exit")
        {
            break;
        }
        else if (hasPipe)
        {
            ExecutePipeline(commands);
        }
        else
        {
            ExecuteCommand(commands[0]);
        }
    }
}