#pragma once
#include "PhysicalMemory.h"
#include "../Types.h"
#include "OSHandler.h"

class VirtualMemory
{
public:
    explicit VirtualMemory(PhysicalMemory& physicalMem, OSHandler& handler);

    void SetPageTableAddress(uint32_t physicalAddress);
    [[nodiscard]] uint32_t GetPageTableAddress() const noexcept;

    [[nodiscard]] uint8_t Read8(uint32_t address, Privilege privilege, bool execute = false) const;
    [[nodiscard]] uint16_t Read16(uint32_t address, Privilege privilege, bool execute = false) const;
    [[nodiscard]] uint32_t Read32(uint32_t address, Privilege privilege, bool execute = false) const;
    [[nodiscard]] uint64_t Read64(uint32_t address, Privilege privilege, bool execute = false) const;

    void Write8(uint32_t address, uint8_t value, Privilege privilege);
    void Write16(uint32_t address, uint16_t value, Privilege privilege);
    void Write32(uint32_t address, uint32_t value, Privilege privilege);
    void Write64(uint32_t address, uint64_t value, Privilege privilege);

    const std::vector<ReferenceRecord>& GetReferenceString() const { return m_refs; }
    void SetTickInterval(uint32_t n) { m_tickInterval = n; }

private:


    bool TryTranslate(uint32_t address, uint32_t size, Access access, Privilege privilege,
                      bool execute, uint32_t& physicalAddress, PageFaultReason& reason) const;
    uint32_t Translate(uint32_t address, uint32_t size, Access access,
                       Privilege privilege, bool execute) const;
    bool CheckEntry(PTE entry, Access access, Privilege privilege, bool execute,
                    PageFaultReason& reason) const;
    void UpdateBits(uint32_t entryAddress, PTE entry, Access access) const;
    void OnSuccess(uint32_t address, Access access);

    PhysicalMemory& m_physicmem;
    OSHandler& m_handler;
    uint32_t m_pageTableAddress;

    bool m_inHandler = false; 
    uint64_t m_clock = 0;
    uint32_t m_tickInterval = 0;
    std::vector<ReferenceRecord> m_refs;
};