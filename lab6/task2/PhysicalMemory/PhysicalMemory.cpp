#include "PhysicalMemory.h"
#include <stdexcept>

PhysicalMemory::PhysicalMemory(PhysicalMemoryConfig cfg)
    : m_config(cfg), m_size(0)
{
    if (cfg.numFrames == 0 || cfg.frameSize == 0)
    {
        throw std::invalid_argument("numFrames and frameSize must not be zero");
    }

    uint64_t totalSize = static_cast<uint64_t>(cfg.numFrames) * cfg.frameSize;
    if (totalSize > 0xFFFFFFFFull)
    {
        throw std::invalid_argument("physical memory size is too big");
    }
 
    m_size = (totalSize);
    m_data.assign(m_size, 0);
}

uint32_t PhysicalMemory::GetSize() const noexcept
{
    return m_size;
}

void PhysicalMemory::CheckAddress(uint32_t address, uint32_t accessSize) const
{
    if (address % accessSize != 0)
    {
        throw std::invalid_argument("misaligned address");
    }
 
    if (static_cast<uint64_t>(address) + accessSize > m_size)
    {
        throw std::out_of_range("address is out of physical memory");
    }
}

uint64_t PhysicalMemory::ReadBytes(uint32_t address, uint32_t count) const
{
    CheckAddress(address, count);
 
    uint64_t value = 0;
    for (uint32_t i = 0; i < count; ++i)
    {
        uint64_t byte = m_data[address + i];
        value = value | (byte << (8 * i));
    }
    return value;
}

void PhysicalMemory::WriteBytes(uint32_t address, uint32_t count, uint64_t value)
{
    CheckAddress(address, count);
 
    for (uint32_t i = 0; i < count; ++i)
    {
        m_data[address + i] = static_cast<uint8_t>(value >> (8 * i));
    }
}

uint8_t PhysicalMemory::Read8(uint32_t address) const
{
    return static_cast<uint8_t>(ReadBytes(address, 1));
}
 
uint16_t PhysicalMemory::Read16(uint32_t address) const
{
    return static_cast<uint16_t>(ReadBytes(address, 2));
}
 
uint32_t PhysicalMemory::Read32(uint32_t address) const
{
    return static_cast<uint32_t>(ReadBytes(address, 4));
}
 
uint64_t PhysicalMemory::Read64(uint32_t address) const
{
    return ReadBytes(address, 8);
}
 
void PhysicalMemory::Write8(uint32_t address, uint8_t value)
{
    WriteBytes(address, 1, value);
}
 
void PhysicalMemory::Write16(uint32_t address, uint16_t value)
{
    WriteBytes(address, 2, value);
}
 
void PhysicalMemory::Write32(uint32_t address, uint32_t value)
{
    WriteBytes(address, 4, value);
}
 
void PhysicalMemory::Write64(uint32_t address, uint64_t value)
{
    WriteBytes(address, 8, value);
}