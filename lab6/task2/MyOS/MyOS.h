#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "OSHandler.h"
#include "PhysicalMemory.h"
#include "../VirtualMemory/SwapManager.h"
#include "../VirtualMemory/VMContext.h"
#include "VirtualMemory.h"

const uint32_t USER_BASE_VPN = 0x400;

struct OsStats
{
    uint64_t pageFaults = 0;
    uint64_t zeroFills = 0;
    uint64_t swapReads = 0;
    uint64_t swapWrites = 0;
    uint64_t evictions = 0;
    uint64_t dirtyEvictions = 0;
    uint64_t protectionFaults = 0;
    uint64_t invalidFaults = 0;
};

struct OptComparison
{
    uint64_t references = 0;
    uint64_t frames = 0;
    uint64_t actualFaults = 0;
    uint64_t optFaults = 0;
};

class MyOS : public OSHandler
{
public:
    MyOS(PhysicalMemory& phys, uint32_t kernelFrames, uint32_t maxResident,
         uint32_t agingInterval, const std::filesystem::path& swapPath);

    void Initialize(VirtualMemory& vm);

    void MapRegion(uint32_t startVpn, uint32_t count, bool writable = true, bool executable = false);

    bool OnPageFault(VirtualMemory& vm, uint32_t vpn, Access access, PageFaultReason reason) override;
    void OnTimerTick(VirtualMemory& vm) override;

    const OsStats& GetStats() const { return m_stats; }
    uint32_t GetResidentCount() const { return m_residentCount; }

    std::vector<uint32_t> GetUserReferenceString() const;
    OptComparison CompareWithOpt() const;
    std::string BuildReport() const;

private:
    struct Region
    {
        uint32_t start;
        uint32_t count;
        bool writable;
        bool executable;
    };

    struct PageInfo
    {
        bool present = false;
        uint32_t frame = 0;
        bool hasSlot = false;
        uint32_t slot = 0;
        uint8_t age = 0;
        uint64_t loadTime = 0;
    };

    const Region* FindRegion(uint32_t vpn) const;
    bool EnsurePageTable(uint32_t pdi);
    uint32_t PteAddress(uint32_t vpn);
    PTE ReadPte(uint32_t vpn);
    void WritePte(uint32_t vpn, PTE pte);
    uint32_t GetFrame();
    uint32_t ChooseVictim();
    uint32_t EvictPage();
    void LoadPage(uint32_t vpn, uint32_t frame, const Region& region);

    PhysicalMemory& m_phys;
    uint32_t m_kernelFrames;
    uint32_t m_maxResident;
    uint32_t m_agingInterval;
    std::filesystem::path m_swapPath;

    VirtualMemory* m_vm = nullptr;
    std::unique_ptr<VMSupervisorContext> m_ctx;
    std::unique_ptr<SwapManager> m_swap;

    std::vector<Region> m_regions;
    std::map<uint32_t, PageInfo> m_pages;
    std::vector<uint32_t> m_freeFrames;
    std::vector<uint32_t> m_freeTableFrames;
    uint32_t m_residentCount = 0;
    uint64_t m_loadCounter = 0;
    OsStats m_stats;
};