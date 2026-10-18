#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cstring>
#include <cerrno>
#include <cstdlib>
#include <ctime>
#include <csignal>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>

const size_t MAX_MESSAGE = 1024;
const size_t MAX_RECORD = 8192;

bool shutdownRequested = false;

std::string CurrentDateTime()
{
    time_t now = time(nullptr);
    struct tm tmNow;

    if (localtime_r(&now, &tmNow) == nullptr)
    {
        return "0000-00-00 00:00:00";
    }

    char buffer[32];

    if (strftime(buffer, sizeof(buffer),
                 "%Y-%m-%d %H:%M:%S", &tmNow) == 0)
    {
        return "0000-00-00 00:00:00";
    }

    return buffer;
}

bool ValidPositiveNumber(const std::string& value)
{
    if (value.empty())
    {
        return false;
    }

    for (unsigned char ch : value)
    {
        if (ch < '0' || ch > '9')
        {
            return false;
        }
    }

    return value != "0";
}

bool SendResponse(
    const std::string& responsePath,
    const std::string& requestId,
    const std::string& status,
    const std::string& message)
{
    const std::string prefix = "/tmp/event-service-";

    if (responsePath.compare(0, prefix.size(), prefix) != 0)
    {
        std::cerr << "event-service: invalid response FIFO path\n";
        return false;
    }

    struct stat st;

    if (lstat(responsePath.c_str(), &st) == -1)
    {
        std::cerr << "event-service: response FIFO unavailable\n";
        return false;
    }

    if (!S_ISFIFO(st.st_mode))
    {
        std::cerr << "event-service: response path is not a FIFO\n";
        return false;
    }

    int fd = open(responsePath.c_str(), O_WRONLY | O_NONBLOCK);

    if (fd == -1)
    {
        int savedErrno = errno;

        std::cerr << "event-service: open response FIFO: "
                  << strerror(savedErrno) << '\n';

        return false;
    }

    std::string response =
        requestId + "|" + status + "|" + message + "\n";

    ssize_t written;

    do
    {
        written = write(fd, response.data(), response.size());
    }
    while (written == -1 && errno == EINTR);

    bool success = true;

    if (written == -1)
    {
        int savedErrno = errno;

        std::cerr << "event-service: write response: "
                  << strerror(savedErrno) << '\n';

        success = false;
    }
    else if (static_cast<size_t>(written) != response.size())
    {
        std::cerr << "event-service: incomplete response write\n";
        success = false;
    }

    if (close(fd) == -1)
    {
        perror("event-service: close response FIFO");
        success = false;
    }

    return success;
}

bool ParseRecord(
    const std::string& record,
    std::vector<std::string>& fields)
{
    fields.clear();

    size_t position = 0;

    for (int i = 0; i < 4; ++i)
    {
        size_t separator = record.find('|', position);

        if (separator == std::string::npos)
        {
            return false;
        }

        fields.push_back(
            record.substr(position, separator - position));

        position = separator + 1;
    }

    fields.push_back(record.substr(position));

    return fields.size() == 5;
}

bool ProcessRecord(const std::string& record, std::ofstream& logFile)
{
    std::vector<std::string> fields;

    if (!ParseRecord(record, fields))
    {
        std::cerr << "event-service: invalid request format\n";
        return false;
    }

    const std::string& requestId = fields[0];
    const std::string& pidText = fields[1];
    const std::string& level = fields[2];
    const std::string& responsePath = fields[3];
    const std::string& message = fields[4];

    if (!ValidPositiveNumber(requestId) ||
        !ValidPositiveNumber(pidText))
    {
        std::cerr << "event-service: invalid request ID or PID\n";
        return false;
    }

    if (message.find('\n') != std::string::npos ||
        message.find('\r') != std::string::npos ||
        message.find('|') != std::string::npos)
    {
        SendResponse(
            responsePath, requestId,
            "ERROR", "invalid message");

        return false;
    }

    if (message.size() > MAX_MESSAGE)
    {
        SendResponse(
            responsePath, requestId,
            "ERROR", "message is too long");

        return false;
    }

    if (level == "SHUTDOWN")
    {
        if (!message.empty())
        {
            SendResponse(
                responsePath, requestId,
                "ERROR", "invalid shutdown request");

            return false;
        }

        SendResponse(
            responsePath, requestId,
            "OK", "shutdown");

        std::cout << "event-service: shutdown requested\n" << std::flush;

        return true;
    }

    if (level != "INFO" &&
        level != "WARN" &&
        level != "ERROR")
    {
        SendResponse(
            responsePath, requestId,
            "ERROR", "invalid event level");

        return false;
    }

    std::string timestamp = CurrentDateTime();

    std::ostringstream output;

    output << timestamp
           << " [" << level << "] "
           << "pid=" << pidText
           << " " << message;

    std::string event = output.str();

    std::cout << event << '\n' << std::flush;

    logFile << event << '\n';
    logFile.flush();

    if (!logFile)
    {
        std::cerr << "event-service: failed to write events.log\n";

        SendResponse(
            responsePath, requestId,
            "ERROR", "log write failed");

        return false;
    }

    SendResponse(
        responsePath, requestId,
        "OK", "event stored");

    return false;
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::cerr << "Usage: event-service <fifo-path>\n";
        return 1;
    }

    const std::string fifoPath = argv[1];

    signal(SIGPIPE, SIG_IGN);

    if (mkfifo(fifoPath.c_str(), 0666) == -1)
    {
        if (errno == EEXIST)
        {
            struct stat st;

            if (lstat(fifoPath.c_str(), &st) == -1)
            {
                perror("event-service: lstat");
                return 1;
            }

            if (!S_ISFIFO(st.st_mode))
            {
                std::cerr << "event-service: path exists and is not a FIFO\n";
            }
            else
            {
                std::cerr << "event-service: FIFO already exists; "
                          << "refusing to reuse it\n";
            }

            return 1;
        }

        perror("event-service: mkfifo");
        return 1;
    }

    int fifoFd = open(
        fifoPath.c_str(),
        O_RDWR | O_NONBLOCK);

    if (fifoFd == -1)
    {
        perror("event-service: open FIFO");

        if (unlink(fifoPath.c_str()) == -1)
        {
            perror("event-service: unlink FIFO");
        }

        return 1;
    }

    std::ofstream logFile("events.log", std::ios::app);

    if (!logFile)
    {
        std::cerr << "event-service: cannot open events.log\n";

        if (close(fifoFd) == -1)
        {
            perror("event-service: close FIFO");
        }

        if (unlink(fifoPath.c_str()) == -1)
        {
            perror("event-service: unlink FIFO");
        }

        return 1;
    }

    std::cout << "event-service: listening on " << fifoPath << '\n' << std::flush;

    std::string pending;
    char buffer[4096];

    bool discardingLongRecord = false;

    while (!shutdownRequested)
    {
        ssize_t bytesRead = read(
            fifoFd, buffer, sizeof(buffer));

        if (bytesRead == -1)
        {
            if (errno == EINTR)
            {
                continue;
            }

            if (errno == EAGAIN || errno == EWOULDBLOCK)
            {
                usleep(10000);
                continue;
            }

            perror("event-service: read");
            break;
        }

        if (bytesRead == 0)
        {
            usleep(10000);
            continue;
        }

        for (ssize_t i = 0; i < bytesRead; ++i)
        {
            char ch = buffer[i];

            if (discardingLongRecord)
            {
                if (ch == '\n')
                {
                    discardingLongRecord = false;
                }

                continue;
            }

            if (ch == '\n')
            {
                if (!pending.empty())
                {
                    shutdownRequested =
                        ProcessRecord(pending, logFile);
                }

                pending.clear();

                if (shutdownRequested)
                {
                    break;
                }

                continue;
            }

            pending += ch;

            if (pending.size() > MAX_RECORD)
            {
                std::cerr << "event-service: request is too long\n";

                pending.clear();
                discardingLongRecord = true;
            }
        }
    }

    if (close(fifoFd) == -1)
    {
        perror("event-service: close FIFO");
    }

    logFile.close();

    if (logFile.fail())
    {
        std::cerr << "event-service: error closing events.log\n";
    }

    if (unlink(fifoPath.c_str()) == -1)
    {
        perror("event-service: unlink FIFO");
        return 1;
    }

    std::cout << "event-service: stopped\n";

    return 0;
}