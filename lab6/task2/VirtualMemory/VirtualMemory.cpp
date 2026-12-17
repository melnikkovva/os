#include "VirtualMemory.h"
#include <stdexcept>

VirtualMemory::VirtualMemory(PhysicalMemory& physicalMem, OSHandler& handler)
    : m_physicmem(physicalMem), m_handler(handler), m_pageTableAddress(0){}

void VirtualMemory::SetPageTableAddress(uint32_t physicalAddress)
{
    if (physicalAddress % 4096 != 0)
    {
        throw std::invalid_argument("page directory address must be a multiple of 4096");
    }
    m_pageTableAddress = physicalAddress;
}

uint32_t VirtualMemory::GetPageTableAddress() const noexcept
{
    return m_pageTableAddress;
}

bool VirtualMemory::CheckEntry(PTE entry, Access access, Privilege privilege, bool execute,
                               PageFaultReason& reason) const
{
    if (!entry.IsPresent())
    {
        reason = PageFaultReason::NotPresent;
        return false;
    }
    if (privilege == Privilege::User && !entry.IsUser())
    {
        reason = PageFaultReason::UserAccessToSupervisor;
        return false;
    }
    if (access == Access::Write && !entry.IsWritable())
    {
        reason = PageFaultReason::WriteToReadOnly;
        return false;
    }
    if (execute && entry.IsNX())
    {
        reason = PageFaultReason::ExecOnNX;
        return false;
    }
    return true;
}

void VirtualMemory::UpdateBits(uint32_t entryAddress, PTE entry, Access access) const
{
    PTE updated = entry;
    updated.SetAccessed(true);
    if (access == Access::Write)
    {
        updated.SetDirty(true);
    }
 
    if (updated.raw != entry.raw)
    {
        m_physicmem.Write32(entryAddress, updated.raw);
    }
}

bool VirtualMemory::TryTranslate(uint32_t address, uint32_t size, Access access, Privilege privilege,
                                 bool execute, uint32_t& physicalAddress, PageFaultReason& reason) const
{
    if (address % size != 0)
    {
        reason = PageFaultReason::MisalignedAccess;
        return false;
    }
 
    uint32_t directoryIndex = address >> 22;
    uint32_t tableIndex = (address >> 12) & 0x3FF;
    uint32_t offset = address & 0xFFF;
 
    uint64_t pdeAddress = static_cast<uint64_t>(m_pageTableAddress) + directoryIndex * 4;
    if (pdeAddress + 4 > m_physicmem.GetSize())
    {
        reason = PageFaultReason::PhysicalAccessOutOfRange;
        return false;
    }
    PTE pde;
    pde.raw = m_physicmem.Read32(static_cast<uint32_t>(pdeAddress));
    if (!CheckEntry(pde, access, privilege, execute, reason))
    {
        return false;
    }
 
    uint64_t tableAddress = static_cast<uint64_t>(pde.GetRealFrame()) * 4096; 
    uint64_t pteAddress = tableAddress + tableIndex * 4;
    if (pteAddress + 4 > m_physicmem.GetSize())
    {
        reason = PageFaultReason::PhysicalAccessOutOfRange;
        return false;
    }
    PTE pte;
    pte.raw = m_physicmem.Read32(static_cast<uint32_t>(pteAddress));
    if (!CheckEntry(pte, access, privilege, execute, reason))
    {
        return false;
    }
 
    uint64_t dataAddress = (static_cast<uint64_t>(pte.GetRealFrame()) * 4096) + offset;
    if (dataAddress + size > m_physicmem.GetSize())
    {
        reason = PageFaultReason::PhysicalAccessOutOfRange;
        return false;
    }
 
    UpdateBits(static_cast<uint32_t>(pdeAddress), pde, access);
    UpdateBits(static_cast<uint32_t>(pteAddress), pte, access);
 
    physicalAddress = static_cast<uint32_t>(dataAddress);
    return true;
}

void VirtualMemory::OnSuccess(uint32_t address, Access access)
{
    if (m_inHandler)
    {
        return;  
    }
    m_clock++;
    m_refs.push_back({ address >> 12, access, m_clock });

    if (m_tickInterval != 0 && m_clock % m_tickInterval == 0)
    {
        m_inHandler = true;
        m_handler.OnTimerTick(*this);
        m_inHandler = false;
    }
}
 
uint32_t VirtualMemory::Translate(uint32_t address, uint32_t size, Access access,
                                  Privilege privilege, bool execute)
{
    uint32_t physicalAddress = 0;
    PageFaultReason reason = PageFaultReason::NotPresent;

    if (TryTranslate(address, size, access, privilege, execute, physicalAddress, reason))
    {
        OnSuccess(address, access);
        return physicalAddress;
    }

    if (m_inHandler)
    {
        throw std::runtime_error("double fault: page fault inside the page fault handler");
    }

    bool handled = false;
    m_inHandler = true;
    try
    {
        handled = m_handler.OnPageFault(*this, address >> 12, access, reason);
    }
    catch (...)
    {
        m_inHandler = false;
        throw;
    }
    m_inHandler = false;

    if (handled && TryTranslate(address, size, access, privilege, execute, physicalAddress, reason))
    {
        OnSuccess(address, access);
        return physicalAddress;
    }

    throw std::runtime_error("page fault: access failed");
}
 
uint8_t VirtualMemory::Read8(uint32_t address, Privilege privilege, bool execute)
{
    uint32_t physicalAddress = Translate(address, 1, Access::Read, privilege, execute);
    return m_physicmem.Read8(physicalAddress);
}
 
uint16_t VirtualMemory::Read16(uint32_t address, Privilege privilege, bool execute)
{
    uint32_t physicalAddress = Translate(address, 2, Access::Read, privilege, execute);
    return m_physicmem.Read16(physicalAddress);
}
 
uint32_t VirtualMemory::Read32(uint32_t address, Privilege privilege, bool execute)
{
    uint32_t physicalAddress = Translate(address, 4, Access::Read, privilege, execute);
    return m_physicmem.Read32(physicalAddress);
}
 
uint64_t VirtualMemory::Read64(uint32_t address, Privilege privilege, bool execute)
{
    uint32_t physicalAddress = Translate(address, 8, Access::Read, privilege, execute);
    return m_physicmem.Read64(physicalAddress);
}
 
void VirtualMemory::Write8(uint32_t address, uint8_t value, Privilege privilege)
{
    uint32_t physicalAddress = Translate(address, 1, Access::Write, privilege, false);
    m_physicmem.Write8(physicalAddress, value);
}
 
void VirtualMemory::Write16(uint32_t address, uint16_t value, Privilege privilege)
{
    uint32_t physicalAddress = Translate(address, 2, Access::Write, privilege, false);
    m_physicmem.Write16(physicalAddress, value);
}
 
void VirtualMemory::Write32(uint32_t address, uint32_t value, Privilege privilege)
{
    uint32_t physicalAddress = Translate(address, 4, Access::Write, privilege, false);
    m_physicmem.Write32(physicalAddress, value);
}
 
void VirtualMemory::Write64(uint32_t address, uint64_t value, Privilege privilege)
{
    uint32_t physicalAddress = Translate(address, 8, Access::Write, privilege, false);
    m_physicmem.Write64(physicalAddress, value);
}
 
 
