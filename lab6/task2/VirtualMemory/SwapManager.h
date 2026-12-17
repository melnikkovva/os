#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <vector>
#include "VMContext.h"

class SwapManager
{
public:
    explicit SwapManager(VMSupervisorContext& vmContext, const std::filesystem::path& path);

    uint32_t AllocateSlot(uint32_t virtualPageNumber);
    void FreeSlot(uint32_t virtualPageNumber);
    void ReadPage(uint32_t slot, uint32_t virtualPageNumber);
    void WritePage(uint32_t slot, uint32_t virtualPageNumber);

private:
    VMSupervisorContext& m_ctx;
    std::fstream m_file;
    std::map<uint32_t, uint32_t> m_slotOfPage;
    std::vector<uint32_t> m_freeSlots;
    uint32_t m_nextSlot = 0;
};