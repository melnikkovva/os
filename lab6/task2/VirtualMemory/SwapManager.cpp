#include "SwapManager.h"
#include <stdexcept>

SwapManager::SwapManager(VMSupervisorContext& vmContext, const std::filesystem::path& path)
    : m_ctx(vmContext)
{
    m_file.open(path, std::ios::in | std::ios::out | std::ios::binary | std::ios::trunc);
    if (!m_file)
    {
        throw std::runtime_error("cannot open swap file");
    }
}

uint32_t SwapManager::AllocateSlot(uint32_t vpn)
{
    auto it = m_slotOfPage.find(vpn);
    if (it != m_slotOfPage.end())
    {
        return it->second;
    }

    uint32_t slot;
    if (!m_freeSlots.empty())
    {
        slot = m_freeSlots.back();
        m_freeSlots.pop_back();
    }
    else
    {
        slot = m_nextSlot;
        m_nextSlot++;
    }
    m_slotOfPage[vpn] = slot;
    return slot;
}

void SwapManager::FreeSlot(uint32_t vpn)
{
    auto it = m_slotOfPage.find(vpn);
    if (it == m_slotOfPage.end())
    {
        return;
    }
    m_freeSlots.push_back(it->second);
    m_slotOfPage.erase(it);
}

void SwapManager::WritePage(uint32_t slot, uint32_t vpn)
{
    if (slot >= m_nextSlot)
    {
        throw std::out_of_range("bad swap slot");
    }
    std::vector<char> buffer(4096);
    uint32_t base = vpn << 12;
    for (uint32_t i = 0; i < 4096; i++)
    {
        buffer[i] = static_cast<char>(m_ctx.Read8(base + i));
    }
    m_file.clear();
    m_file.seekp(static_cast<std::streamoff>(slot) * 4096);
    m_file.write(buffer.data(), 4096);
    m_file.flush();
    if (!m_file)
    {
        throw std::runtime_error("swap write failed");
    }
}

void SwapManager::ReadPage(uint32_t slot, uint32_t vpn)
{
    if (slot >= m_nextSlot)
    {
        throw std::out_of_range("bad swap slot");
    }
    std::vector<char> buffer(4096);
    m_file.clear();
    m_file.seekg(static_cast<std::streamoff>(slot) * 4096);
    m_file.read(buffer.data(), 4096);
    if (m_file.gcount() != 4096)
    {
        throw std::runtime_error("swap read failed");
    }
    uint32_t base = vpn << 12;
    for (uint32_t i = 0; i < 4096; i++)
    {
        m_ctx.Write8(base + i, static_cast<uint8_t>(buffer[i]));
    }
}