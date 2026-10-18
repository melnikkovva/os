#include <iostream>
#include <string>
#include <cstring>
#include <cerrno>
#include <chrono>
#include <thread>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>

const size_t MAX_MESSAGE = 1024;
const int RESPONSE_TIMEOUT_SECONDS = 5;

void CleanupResponseFifo(const std::string& path, int& fd)
{
    if (fd != -1)
    {
        if (close(fd) == -1)
        {
            perror("event-send: close response FIFO");
        }

        fd = -1;
    }

    if (unlink(path.c_str()) == -1 && errno != ENOENT)
    {
        perror("event-send: unlink response FIFO");
    }
}

bool ValidMessage(const std::string& message)
{
    if (message.empty() || message.size() > MAX_MESSAGE)
    {
        return false;
    }

    return message.find('|') == std::string::npos 
            && message.find('\n') == std::string::npos 
            && message.find('\r') == std::string::npos;
}

int main(int argc, char* argv[])
{
    if (argc < 3)
    {
        std::cerr << "Usage:\n" 
        << "  event-send <fifo-path> INFO|WARN|ERROR <message>\n"
        << "  event-send <fifo-path> --shutdown\n";

        return 1;
    }

    const std::string serviceFifo = argv[1];

    const long long pid = static_cast<long long>(getpid());
    const std::string requestId = std::to_string(pid);

    std::string level;
    std::string message;

    if (std::string(argv[2]) == "--shutdown")
    {
        if (argc != 3)
        {
            std::cerr << "event-send: invalid shutdown command\n";
            return 1;
        }

        level = "SHUTDOWN";
    }
    else
    {
        if (argc != 4)
        {
            std::cerr << "event-send: expected a level and a message\n";
            return 1;
        }

        level = argv[2];
        message = argv[3];

        if (!ValidMessage(message))
        {
            std::cerr << "event-send: invalid message "
                      << "(must contain 1-1024 bytes and no | or newline)\n";

            return 1;
        }
    }

    const std::string responseFifo = "/tmp/event-service-" + requestId + ".fifo";

    if (mkfifo(responseFifo.c_str(), 0600) == -1)
    {
        if (errno == EEXIST)
        {
            std::cerr << "event-send: response FIFO already exists: " << responseFifo << '\n';
        }
        else
        {
            perror("event-send: mkfifo");
        }

        return 1;
    }

    int responseFd = -1;
    int requestFd = -1;

    responseFd = open(responseFifo.c_str(), O_RDONLY | O_NONBLOCK);

    if (responseFd == -1)
    {
        perror("event-send: open response FIFO");
        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }

    std::string request = requestId + "|" + requestId + "|" + level + "|" + responseFifo + "|" + message + "\n";

    requestFd = open(serviceFifo.c_str(), O_WRONLY | O_NONBLOCK);

    if (requestFd == -1)
    {
        if (errno == ENOENT || errno == ENXIO)
        {
            std::cerr << "event-send: service is not available\n";
        }
        else
        {
            std::cerr << "event-send: open request FIFO: " << strerror(errno) << '\n';
        }

        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }

    errno = 0;
    long pipeBuf = fpathconf(requestFd, _PC_PIPE_BUF);

    if (pipeBuf == -1)
    {
        if (errno != 0)
        {
            std::cerr << "event-send: fpathconf: " << strerror(errno) << '\n';
        }
        else
        {
            std::cerr << "event-send: cannot determine PIPE_BUF\n";
        }

        if (close(requestFd) == -1)
        {
            perror("event-send: close request FIFO");
        }

        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }

    if (request.size() > static_cast<size_t>(pipeBuf))
    {
        std::cerr << "event-send: request exceeds PIPE_BUF\n";

        if (close(requestFd) == -1)
        {
            perror("event-send: close request FIFO");
        }

        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }

    ssize_t written;

    do
    {
        written = write(requestFd, request.data(), request.size());
    }
    while (written == -1 && errno == EINTR);

    if (written == -1)
    {
        int savedErrno = errno;

        if (savedErrno == EPIPE || savedErrno == ENXIO || savedErrno == ENOENT)
        {
            std::cerr << "event-send: service is not available\n";
        }
        else
        {
            std::cerr << "event-send: write: " << strerror(savedErrno) << '\n';
        }

        close(requestFd);
        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }

    if (static_cast<size_t>(written) != request.size())
    {
        std::cerr << "event-send: incomplete request write\n";

        close(requestFd);
        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }

    if (close(requestFd) == -1)
    {
        perror("event-send: close request FIFO");
        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }

    requestFd = -1;

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(RESPONSE_TIMEOUT_SECONDS);
    std::string response;
    char buffer[1024];

    bool received = false;

    while (std::chrono::steady_clock::now() < deadline)
    {
        ssize_t bytesRead = read(responseFd, buffer, sizeof(buffer));

        if (bytesRead == -1)
        {
            if (errno == EINTR)
            {
                continue;
            }

            if (errno == EAGAIN || errno == EWOULDBLOCK)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                continue;
            }

            perror("event-send: read response");
            CleanupResponseFifo(responseFifo, responseFd);
            return 1;
        }

        if (bytesRead == 0)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        response.append(buffer, static_cast<size_t>(bytesRead));

        size_t newline = response.find('\n');

        if (newline != std::string::npos)
        {
            response.resize(newline);
            received = true;
            break;
        }

        if (response.size() > 4096)
        {
            std::cerr << "event-send: response is too long\n";
            CleanupResponseFifo(responseFifo, responseFd);
            return 1;
        }
    }

    if (!received)
    {
        std::cerr << "event-send: timeout waiting for response\n";
        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }

    size_t first = response.find('|');
    size_t second = response.find('|', first == std::string::npos ? 0 : first + 1);

    if (first == std::string::npos || second == std::string::npos)
    {
        std::cerr << "event-send: invalid response\n";
        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }

    std::string receivedId = response.substr(0, first);
    std::string status = response.substr(first + 1, second - first - 1);

    std::string responseMessage = response.substr(second + 1);

    if (receivedId != requestId)
    {
        std::cerr << "event-send: response ID mismatch\n";
        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }

    if (status == "OK")
    {
        std::cout << "OK";
        if (!responseMessage.empty())
        {
            std::cout << " " << responseMessage;
        }
        std::cout << '\n';
    }
    else if (status == "ERROR")
    {
        std::cerr << "ERROR " << responseMessage << '\n';
        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }
    else
    {
        std::cerr << "event-send: unknown response status\n";
        CleanupResponseFifo(responseFifo, responseFd);
        return 1;
    }

    CleanupResponseFifo(responseFifo, responseFd);
}