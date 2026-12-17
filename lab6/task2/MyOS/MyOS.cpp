#include "MyOS.h"
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include "../Analyse.h"

MyOS::MyOS(PhysicalMemory& phys, uint32_t kernelFrames, uint32_t maxResident,
           uint32_t agingInterval, const std::filesystem::path& swapPath)
    : m_phys(phys), m_kernelFrames(kernelFrames), m_maxResident(maxResident),
      m_agingInterval(agingInterval), m_swapPath(swapPath)
{
}

void MyOS::Initialize(VirtualMemory& vm)
{
    uint32_t totalFrames = m_phys.GetSize() / 4096;
    if (m_kernelFrames < 3 || m_kernelFrames > 1024 || m_kernelFrames >= totalFrames)
    {
        throw std::invalid_argument("bad kernelFrames");
    }

    PTE pde;
    pde.SetFrame(1);
    pde.SetPresent(true);
    pde.SetWritable(true);
    pde.SetUser(false);
    m_phys.Write32(0, pde.raw);

    for (uint32_t f = 0; f < m_kernelFrames; f++)
    {
        PTE e;
        e.SetFrame(f);   
        e.SetPresent(true);
        e.SetWritable(true);
        e.SetUser(false);
        e.SetNX(true);
        m_phys.Write32(4096 + f * 4, e.raw);
    }
    vm.SetPageTableAddress(0);

    m_vm = &vm;
    m_ctx = std::make_unique<VMSupervisorContext>(vm);
    m_swap = std::make_unique<SwapManager>(*m_ctx, m_swapPath);

    for (uint32_t f = m_kernelFrames - 1; f >= 2; f--)
    {
        m_freeTableFrames.push_back(f);
    }
    for (uint32_t f = totalFrames - 1; f >= m_kernelFrames; f--)
    {
        m_freeFrames.push_back(f);
    }

    uint32_t userFrames = totalFrames - m_kernelFrames;
    if (m_maxResident == 0 || m_maxResident > userFrames)
    {
        m_maxResident = userFrames;
    }

    vm.SetTickInterval(m_agingInterval);
}

void MyOS::MapRegion(uint32_t startVpn, uint32_t count, bool writable, bool executable)
{
    if (count == 0 || startVpn < USER_BASE_VPN || static_cast<uint64_t>(startVpn) + count > (1u << 20))
    {
        throw std::invalid_argument("bad region");
    }
    for (const Region& r : m_regions)
    {
        if (startVpn < r.start + r.count && r.start < startVpn + count)
        {
            throw std::invalid_argument("region overlaps");
        }
    }
    m_regions.push_back({ startVpn, count, writable, executable });
}

const MyOS::Region* MyOS::FindRegion(uint32_t vpn) const
{
    for (const Region& r : m_regions)
    {
        if (vpn >= r.start && vpn < r.start + r.count)
        {
            return &r;
        }
    }
    return nullptr;
}

bool MyOS::EnsurePageTable(uint32_t pdi)
{
    PTE pde;
    pde.raw = m_ctx->Read32(pdi * 4);  
    if (pde.IsPresent())
    {
        return true;
    }
    if (m_freeTableFrames.empty())
    {
        return false;
    }

    uint32_t frame = m_freeTableFrames.back();
    m_freeTableFrames.pop_back();

    for (uint32_t i = 0; i < 1024; i++)
    {
        m_ctx->Write32(frame * 4096 + i * 4, 0);
    }

    PTE newPde;
    newPde.SetFrame(frame);
    newPde.SetPresent(true);
    newPde.SetWritable(true);
    newPde.SetUser(true);
    m_ctx->Write32(pdi * 4, newPde.raw);
    return true;
}

uint32_t MyOS::PteAddress(uint32_t vpn)
{
    PTE pde;
    pde.raw = m_ctx->Read32((vpn >> 10) * 4);
    return pde.GetRealFrame() * 4096 + (vpn & 0x3FF) * 4;
}

PTE MyOS::ReadPte(uint32_t vpn)
{
    PTE pte;
    pte.raw = m_ctx->Read32(PteAddress(vpn));
    return pte;
}

void MyOS::WritePte(uint32_t vpn, PTE pte)
{
    m_ctx->Write32(PteAddress(vpn), pte.raw);
}

void MyOS::OnTimerTick(VirtualMemory&)
{
    if (!m_ctx)
    {
        return;
    }
    for (auto& item : m_pages)
    {
        uint32_t vpn = item.first;
        PageInfo& info = item.second;
        if (!info.present)
        {
            continue;
        }
        PTE pte = ReadPte(vpn);
        info.age = info.age >> 1;
        if (pte.IsAccessed())
        {
            info.age = info.age | 0x80;
            pte.SetAccessed(false);
            WritePte(vpn, pte);
        }
    }
}

uint32_t MyOS::ChooseVictim()
{
    bool found = false;
    uint32_t victim = 0;
    for (auto& item : m_pages)
    {
        PageInfo& info = item.second;
        if (!info.present)
        {
            continue;
        }
        if (!found)
        {
            found = true;
            victim = item.first;
            continue;
        }
        PageInfo& best = m_pages[victim];
        if (info.age < best.age || (info.age == best.age && info.loadTime < best.loadTime))
        {
            victim = item.first;
        }
    }
    if (!found)
    {
        throw std::logic_error("no pages to evict");
    }
    return victim;
}

uint32_t MyOS::EvictPage()
{
    uint32_t victim = ChooseVictim();
    PageInfo& info = m_pages[victim];
    PTE pte = ReadPte(victim);

    if (pte.IsDirty()) 
    {
        if (!info.hasSlot)
        {
            info.slot = m_swap->AllocateSlot(victim);
            info.hasSlot = true;
        }
        m_swap->WritePage(info.slot, victim);
        m_stats.swapWrites++;
        m_stats.dirtyEvictions++;
    }
    m_stats.evictions++;

    PTE empty;
    empty.raw = 0;
    WritePte(victim, empty); 

    info.present = false;
    m_residentCount--;
    return info.frame;
}

uint32_t MyOS::GetFrame()
{
    if (m_residentCount < m_maxResident && !m_freeFrames.empty())
    {
        uint32_t frame = m_freeFrames.back();
        m_freeFrames.pop_back();
        return frame;
    }
    return EvictPage();
}

void MyOS::LoadPage(uint32_t vpn, uint32_t frame, const Region& region)
{
    PageInfo& info = m_pages[vpn];

    PTE tmp;
    tmp.SetFrame(frame);
    tmp.SetPresent(true);
    tmp.SetWritable(true);
    tmp.SetUser(true);
    tmp.SetNX(!region.executable);
    WritePte(vpn, tmp);

    if (info.hasSlot)
    {
        m_swap->ReadPage(info.slot, vpn);
        m_stats.swapReads++;
    }
    else
    {
        for (uint32_t i = 0; i < 1024; i++)
        {
            m_ctx->Write32(vpn * 4096 + i * 4, 0);
        }
        m_stats.zeroFills++;
    }

    PTE fin = tmp;
    fin.SetWritable(region.writable);
    fin.SetAccessed(false);
    fin.SetDirty(false);
    WritePte(vpn, fin);

    info.present = true;
    info.frame = frame;
    info.age = 0;
    m_loadCounter++;
    info.loadTime = m_loadCounter;
    m_residentCount++;
}

bool MyOS::OnPageFault(VirtualMemory& vm, uint32_t vpn, Access access, PageFaultReason reason)
{
    if (m_vm != &vm)
    {
        throw std::logic_error("MyOS is not initialized");
    }

    if (reason == PageFaultReason::WriteToReadOnly || reason == PageFaultReason::ExecOnNX ||
        reason == PageFaultReason::UserAccessToSupervisor)
    {
        m_stats.protectionFaults++;
        return false;
    }
    if (reason == PageFaultReason::MisalignedAccess || reason == PageFaultReason::PhysicalAccessOutOfRange)
    {
        m_stats.invalidFaults++;
        return false;
    }

    const Region* region = FindRegion(vpn);
    if (region == nullptr)
    {
        m_stats.invalidFaults++; 
        return false;
    }
    if (access == Access::Write && !region->writable)
    {
        m_stats.protectionFaults++;
        return false;
    }

    m_stats.pageFaults++;

    if (!EnsurePageTable(vpn >> 10))
    {
        return false;
    }
    uint32_t frame = GetFrame();
    LoadPage(vpn, frame, *region);
    return true;
}

std::vector<uint32_t> MyOS::GetUserReferenceString() const
{
    std::vector<uint32_t> result;
    if (m_vm == nullptr)
    {
        return result;
    }
    for (const ReferenceRecord& rec : m_vm->GetReferenceString())
    {
        if (FindRegion(rec.vpn) != nullptr)
        {
            result.push_back(rec.vpn);
        }
    }
    return result;
}

OptComparison MyOS::CompareWithOpt() const
{
    std::vector<uint32_t> pages = GetUserReferenceString();
    OptComparison c;
    c.references = pages.size();
    c.frames = m_maxResident;
    c.actualFaults = m_stats.pageFaults;
    c.optFaults = SimulateOpt(pages, m_maxResident);
    return c;
}

std::string MyOS::BuildReport() const
{
    OptComparison cmp = CompareWithOpt();
    double dirtyPercent = 0;
    if (m_stats.evictions > 0)
    {
        dirtyPercent = 100.0 * m_stats.dirtyEvictions / m_stats.evictions;
    }

    std::ostringstream os;
    os << "Обращений:           " << cmp.references << "\n"
       << "Кадров (лимит):      " << cmp.frames << "\n"
       << "Page faults:         " << m_stats.pageFaults << "\n"
       << "Чтений из swap:      " << m_stats.swapReads << "\n"
       << "Записей в swap:      " << m_stats.swapWrites << "\n"
       << "Вытеснений:          " << m_stats.evictions << "\n"
       << "Dirty-вытеснений, %: " << dirtyPercent << "\n"
       << "Ошибок прав:         " << m_stats.protectionFaults << "\n"
       << "Неверных обращений:  " << m_stats.invalidFaults << "\n"
       << "PF (Aging):          " << cmp.actualFaults << "\n"
       << "PF (OPT):            " << cmp.optFaults << "\n";
    return os.str();
}