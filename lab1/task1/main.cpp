#include <iostream>
#include <sys/utsname.h>
#include <cstdlib>
#include <sys/sysinfo.h>
#include <fstream>
#include <string>
#include <stdexcept>
#include <vector>
#include <mntent.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <pwd.h>
#include <climits>
#include <iomanip>
#include <memory>

constexpr unsigned long long BYTES_IN_KB = 1024;
constexpr unsigned long long BYTES_IN_MB = 1024 * 1024;
constexpr unsigned long long BYTES_IN_GB = 1024 * 1024 * 1024;

struct LoadAvg
{
    double oneMinute = -1.0;
    double fiveMinute = -1.0;
    double fifteenMinute = -1.0;

    bool IsValid()
    {
        return oneMinute >= 0;
    }
};

struct DiskInfo
{
    std::string device;
    std::string mountPoint;
    std::string fsType;

    unsigned long long totalBytes = 0;
    unsigned long long availableBytes = 0;
};

std::string GetSystem()
{
    struct utsname buffer;
    if (uname(&buffer) == 0)
    {
        return buffer.sysname;
    }
    else
    {
        throw std::runtime_error("Failed to get system info");
    }
}

std::string GetKernelRelease()
{
    struct utsname buffer;
    if (uname(&buffer) == 0)
    {
        return buffer.release;
    }
    else
    {
        throw std::runtime_error("Failed to get kernel release");
    }
}

std::string GetCoreVersion()
{
    std::ifstream file("/etc/os-release");
    std::string line;

    if (file.is_open())
    {
        while (std::getline(file, line))
        {
            if (line.starts_with("PRETTY_NAME="))
            {
                std::string name = line.substr(12);
                if (!name.empty() && name.front() == '"' && name.back() == '"')
                {
                    name = name.substr(1, name.length() - 2);
                }
                return name;
            }
        }
    }
    return "unknown os";
}

unsigned int GetFreeRamMb()
{
    struct sysinfo info;

    if (sysinfo(&info) == 0)
    {
        return (info.freeram * info.mem_unit) / BYTES_IN_MB;
    }
    else
    {
        throw std::runtime_error("Failed to get system info");
    }
}

unsigned int GetTotalRamMb()
{
    struct sysinfo info;

    if (sysinfo(&info) == 0)
    {
        return info.totalram * info.mem_unit / BYTES_IN_MB;
    }
    else
    {
        throw std::runtime_error("Failed to get system info");
    }
}

unsigned int GetTotalSwapMb()
{
    struct sysinfo info;

    if (sysinfo(&info) == 0)
    {
        return info.totalswap * info.mem_unit / BYTES_IN_MB;
    }
    else
    {
        throw std::runtime_error("Failed to get system info");
    }
}

unsigned int GetFreeSwapMb()
{
    struct sysinfo info;

    if (sysinfo(&info) == 0)
    {
        return info.freeswap * info.mem_unit / BYTES_IN_MB;
    }
    else
    {
        throw std::runtime_error("Failed to get system info");
    }
}

int GetLogicalProcessors()
{
    int processors = get_nprocs(); 
    if (processors == 1)
    {
        throw std::runtime_error("Failed to get the number of logical processors");
    }
    return processors;
} 

LoadAvg GetLoadAvg()
{
    std::ifstream file("/proc/loadavg");
    LoadAvg result;

    if (file.is_open())
    {
        file >> result.oneMinute >> result.fiveMinute >> result.fifteenMinute;
    }
    return result;
}

std::string GetProcessorArchitecture()
{
    struct utsname buffer;

    if (uname(&buffer) == 0)
    {
        return buffer.machine;
    }
    else
    {
        throw std::runtime_error("Failed to get processor architecture");
    }
}

std::vector<DiskInfo> GetMountedDisks()
{
    std::vector<DiskInfo> disks;
    std::unique_ptr<FILE, int(*)(FILE*)> file(setmntent("/proc/mounts", "r"), &endmntent);

    if (!file)
    {
        return disks;
    }

    struct mntent* ent;
    while ((ent = getmntent(file.get())) != nullptr)
    {
        std::string devPath = ent->mnt_fsname;
        std::string mountPoint = ent->mnt_dir;
        std::string fsType = ent->mnt_type;

        if (devPath.find("/dev/") != 0 || devPath.find("/dev/loop") == 0 ||
            fsType == "sqsh" || fsType == "squashfs" || fsType == "devtmpfs")
        {
            continue;
        }

        DiskInfo disk;
        disk.device = devPath;
        disk.mountPoint = mountPoint;
        disk.fsType = fsType;

        struct statvfs vfs;
        if (statvfs(ent->mnt_dir, &vfs) == 0)
        {
            unsigned long long size = vfs.f_frsize;
            disk.totalBytes = static_cast<unsigned long long>(vfs.f_blocks) * size;
            disk.availableBytes = static_cast<unsigned long long>(vfs.f_bavail) * size;
        }

        disks.push_back(disk);
    }

    return disks;
}

std::string GetSystemHostname()
{
    char buffer[HOST_NAME_MAX + 1];

    if (gethostname(buffer, sizeof(buffer)) == 0)
    {
        return std::string(buffer);
    }

    return "unknown hostname";
}

std::string GetCurrentUsername()
{
    char* login = getlogin();
    if (login)
    {
        return std::string(login);
    }

    return "unknown user";
}

unsigned long long GetVirtualMemoryLimitBytes()
{
    std::ifstream file("/proc/meminfo");
    if (!file.is_open())
    {
        return 0;
    }

    std::string key;
    unsigned long long value;
    std::string unit;

    while (file >> key >> value >> unit)
    {
        if (key == "CommitLimit:")
        {
            return value * BYTES_IN_KB;
        }
    }
    return 0;
}

unsigned long long GetVirtualMemoryCommittedBytes()
{
    std::ifstream file("/proc/meminfo");
    if (!file.is_open())
    {
        return 0;
    }

    std::string key;
    unsigned long long value;
    std::string unit;

    while (file >> key >> value >> unit)
    {
        if (key == "Committed_AS:")
        {
            return value * BYTES_IN_KB;
        }
    }
    return 0;
}

unsigned long long GetAvailableVirtualMemoryBytes()
{
    unsigned long long limit = GetVirtualMemoryLimitBytes();
    unsigned long long committed = GetVirtualMemoryCommittedBytes();

    if (limit > committed)
    {
        return limit - committed;
    }
    return 0;
}

int main()
{
    std::cout << "OS: " << GetCoreVersion() << "\n";
    std::cout << "Kernel: " << GetSystem() << " " << GetKernelRelease() << "\n";
    std::cout << "Architecture: " << GetProcessorArchitecture() << "\n";
    std::cout << "Hostname: " << GetSystemHostname() << "\n";
    std::cout << "User: " << GetCurrentUsername() << "\n";
    std::cout << "RAM: " << GetFreeRamMb() << "MB free / " << GetTotalRamMb() << "MB total\n";
    std::cout << "Swap: " << GetTotalSwapMb() << "MB total / " << GetFreeSwapMb() << "MB free\n";
    std::cout << "Virtual memory: " << (GetVirtualMemoryLimitBytes() / BYTES_IN_MB) << " MB\n";
    std::cout << "Processors: " << GetLogicalProcessors() << "\n";
    LoadAvg loadAvg = GetLoadAvg();
    std::cout << "Load average: " << loadAvg.oneMinute << ", " << loadAvg.fiveMinute << ", " << loadAvg.fifteenMinute << "\n";
    std::cout << "Drives:\n";
    std::vector<DiskInfo> disks = GetMountedDisks();
    for (const auto& disk : disks)
    {
        unsigned long long freeGb = disk.availableBytes / BYTES_IN_GB;
        unsigned long long totalGb = disk.totalBytes / BYTES_IN_GB;
        std::cout << "  " << disk.mountPoint << " " << disk.fsType << " " 
          << freeGb << "GB free / " << totalGb << "GB total\n";
    }
}