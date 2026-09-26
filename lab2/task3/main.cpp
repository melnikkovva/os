#include <array>
#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <vector>

struct Command
{
    std::vector<std::string> args;
    std::string inFile;
    std::string outFile;
    bool hasIn = false;
    bool hasOut = false;
};

static void SigChldHandler(int)
{
    int savedErrno = errno;
    while (waitpid(-1, nullptr, WNOHANG) > 0)
    {
    }
    errno = savedErrno;
}

static bool IsLineEmpty(const std::string& inputLine)
{
    for (char symbol : inputLine)
    {
        if (!std::isspace(static_cast<unsigned char>(symbol)))
        {
            return false;
        }
    }
    return true;
}

static bool ProcessRedirections(Command& currentCmd, const std::vector<std::string>& segmentTokens)
{
    for (size_t tokenIdx = 0; tokenIdx < segmentTokens.size(); ++tokenIdx)
    {
        if (segmentTokens[tokenIdx] == "<")
        {
            if (tokenIdx + 1 >= segmentTokens.size())
            {
                return false;
            }
            currentCmd.inFile = segmentTokens[++tokenIdx];
            currentCmd.hasIn = true;
        }
        else if (segmentTokens[tokenIdx] == ">")
        {
            if (tokenIdx + 1 >= segmentTokens.size())
            {
                return false;
            }
            currentCmd.outFile = segmentTokens[++tokenIdx];
            currentCmd.hasOut = true;
        }
        else
        {
            currentCmd.args.push_back(segmentTokens[tokenIdx]);
        }
    }
    return !currentCmd.args.empty();
}

static bool ParseLine(const std::string& rawLine, std::vector<Command>& commandList, bool& isBackground)
{
    std::istringstream streamList(rawLine);
    std::vector<std::string> parsedTokens;
    std::string singleToken;

    while (streamList >> singleToken)
    {
        parsedTokens.push_back(singleToken);
    }

    if (parsedTokens.empty())
    {
        return false;
    }

    isBackground = false;
    if (parsedTokens.back() == "&")
    {
        isBackground = true;
        parsedTokens.pop_back();
        if (parsedTokens.empty())
        {
            return false;
        }
    }

    std::vector<std::vector<std::string>> pipelineSegments;
    std::vector<std::string> currentSegment;

    for (const auto& tokenItem : parsedTokens)
    {
        if (tokenItem == "|")
        {
            if (currentSegment.empty())
            {
                return false;
            }
            pipelineSegments.push_back(currentSegment);
            currentSegment.clear();
        }
        else
        {
            currentSegment.push_back(tokenItem);
        }
    }

    if (currentSegment.empty())
    {
        return false;
    }
    pipelineSegments.push_back(currentSegment);

    for (const auto& segmentItems : pipelineSegments)
    {
        Command parsedCmd;
        if (!ProcessRedirections(parsedCmd, segmentItems))
        {
            return false;
        }
        commandList.push_back(parsedCmd);
    }
    return true;
}

static void CloseAllPipes(std::vector<std::array<int, 2>>& pipeDescriptors)
{
    for (auto& singlePipe : pipeDescriptors)
    {
        close(singlePipe[0]);
        close(singlePipe[1]);
    }
}

static void ConfigureRedirectionsAndPipes(const Command& currentCmd, int processIdx, int totalCmds, std::vector<std::array<int, 2>>& pipeDescriptors)
{
    if (currentCmd.hasIn)
    {
        int inputFd = open(currentCmd.inFile.c_str(), O_RDONLY);
        if (inputFd < 0)
        {
            std::cerr << "mini-shell: " << currentCmd.inFile << ": " << std::strerror(errno) << std::endl;
            _exit(1);
        }
        dup2(inputFd, STDIN_FILENO);
        close(inputFd);
    }
    else if (processIdx > 0)
    {
        dup2(pipeDescriptors[processIdx - 1][0], STDIN_FILENO);
    }

    if (currentCmd.hasOut)
    {
        int outputFd = open(currentCmd.outFile.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (outputFd < 0)
        {
            std::cerr << "mini-shell: " << currentCmd.outFile << ": " << std::strerror(errno) << std::endl;
            _exit(1);
        }
        dup2(outputFd, STDOUT_FILENO);
        close(outputFd);
    }
    else if (processIdx < totalCmds - 1)
    {
        dup2(pipeDescriptors[processIdx][1], STDOUT_FILENO);
    }

    CloseAllPipes(pipeDescriptors);
}

static void ExecuteChildProcess(const Command& currentCmd, int processIdx, int totalCmds, std::vector<std::array<int, 2>>& pipeDescriptors, pid_t groupPid)
{
    if (processIdx == 0)
    {
        setpgid(0, 0);
    }
    else
    {
        setpgid(0, groupPid);
    }

    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
    signal(SIGTSTP, SIG_DFL);
    signal(SIGTTIN, SIG_DFL);
    signal(SIGTTOU, SIG_DFL);

    ConfigureRedirectionsAndPipes(currentCmd, processIdx, totalCmds, pipeDescriptors);

    std::vector<char*> argumentVector;
    for (const auto& argItem : currentCmd.args)
    {
        argumentVector.push_back(const_cast<char*>(argItem.c_str()));
    }
    argumentVector.push_back(nullptr);

    execvp(argumentVector[0], argumentVector.data());
    std::cerr << "mini-shell: " << argumentVector[0] << ": " << std::strerror(errno) << std::endl;
    _exit(0);
}

static void WaitForForegroundJob(const std::vector<pid_t>& childPids, pid_t processGroupPid, pid_t shellPgid, const sigset_t& savedSignalMask)
{
    tcsetpgrp(STDIN_FILENO, processGroupPid);

    for (pid_t childPid : childPids)
    {
        int exitStatus = 0;
        pid_t waitResult;
        do
        {
            waitResult = waitpid(childPid, &exitStatus, 0);
        } 
        while (waitResult == -1 && errno == EINTR);

        if (waitResult == -1)
        {
            std::cerr << "waitpid: " << std::strerror(errno) << std::endl;
            continue;
        }

        if (WIFEXITED(exitStatus))
        {
            int returnCode = WEXITSTATUS(exitStatus);
            if (returnCode != 0)
            {
                std::cerr << "Process " << childPid << " exited with code " << returnCode << std::endl;
            }
        }
        else if (WIFSIGNALED(exitStatus))
        {
            std::cerr << "Process " << childPid << " terminated by signal " << WTERMSIG(exitStatus) << std::endl;
        }
    }

    tcsetpgrp(STDIN_FILENO, shellPgid);
    sigprocmask(SIG_SETMASK, &savedSignalMask, nullptr);
}

static int ExecutePipeline(const std::vector<Command>& commandList, bool isBackground, pid_t shellPgid)
{
    const int totalCommands = static_cast<int>(commandList.size());
    std::vector<std::array<int, 2>> pipeDescriptors(totalCommands - 1);

    for (int pipeIdx = 0; pipeIdx < totalCommands - 1; ++pipeIdx)
    {
        if (pipe(pipeDescriptors[pipeIdx].data()) == -1)
        {
            std::cerr << "pipe: " << std::strerror(errno) << std::endl;
            for (int closeIdx = 0; closeIdx < pipeIdx; ++closeIdx)
            {
                close(pipeDescriptors[closeIdx][0]);
                close(pipeDescriptors[closeIdx][1]);
            }
            return -1;
        }
    }

    pid_t processGroupPid = -1;
    std::vector<pid_t> spawnedPids;

    sigset_t blockedSignalMask, savedSignalMask;
    if (!isBackground)
    {
        sigemptyset(&blockedSignalMask);
        sigaddset(&blockedSignalMask, SIGCHLD);
        sigprocmask(SIG_BLOCK, &blockedSignalMask, &savedSignalMask);
    }

    for (int cmdIdx = 0; cmdIdx < totalCommands; ++cmdIdx)
    {
        pid_t spawnedPid = fork();
        if (spawnedPid == -1)
        {
            std::cerr << "fork: " << std::strerror(errno) << std::endl;
            CloseAllPipes(pipeDescriptors);
            if (!isBackground)
            {
                sigprocmask(SIG_SETMASK, &savedSignalMask, nullptr);
            }
            return -1;
        }

        if (spawnedPid == 0)
        {
            ExecuteChildProcess(commandList[cmdIdx], cmdIdx, totalCommands, pipeDescriptors, processGroupPid);
        }

        if (cmdIdx == 0)
        {
            processGroupPid = spawnedPid;
        }
        setpgid(spawnedPid, processGroupPid);
        spawnedPids.push_back(spawnedPid);
    }

    CloseAllPipes(pipeDescriptors);

    if (!isBackground)
    {
        WaitForForegroundJob(spawnedPids, processGroupPid, shellPgid, savedSignalMask);
    }
    else
    {
        std::cout << "Started background job " << processGroupPid << std::endl;
    }

    return 0;
}

int main()
{
    pid_t shellPgid = getpid();
    setpgid(0, shellPgid);

    signal(SIGINT, SIG_IGN);
    signal(SIGQUIT, SIG_IGN);
    signal(SIGTSTP, SIG_IGN);
    signal(SIGTTIN, SIG_IGN);
    signal(SIGTTOU, SIG_IGN);

    struct sigaction signalAction;
    std::memset(&signalAction, 0, sizeof(signalAction));
    signalAction.sa_handler = SigChldHandler;
    sigemptyset(&signalAction.sa_mask);
    signalAction.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &signalAction, nullptr);

    tcsetpgrp(STDIN_FILENO, shellPgid);

    std::string inputLine;
    while (true)
    {
        std::cout << "> ";

        if (!std::getline(std::cin, inputLine))
        {
            std::cout << std::endl;
            break;
        }

        if (IsLineEmpty(inputLine))
        {
            continue;
        }

        std::vector<Command> commandList;
        bool isBackground = false;

        if (!ParseLine(inputLine, commandList, isBackground))
        {
            std::cerr << "mini-shell: invalid pipeline" << std::endl;
            continue;
        }

        if (commandList.size() == 1 &&
            commandList[0].args.size() == 1 &&
            commandList[0].args[0] == "exit" &&
            !commandList[0].hasIn &&
            !commandList[0].hasOut)
        {
            break;
        }

        ExecutePipeline(commandList, isBackground, shellPgid);
    }
}