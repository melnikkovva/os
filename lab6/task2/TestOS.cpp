#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>
#include <filesystem>
#include <random>
#include <string>
#include "MyOS/MyOS.h"
#include "Analyse.h"

const uint32_t BASE = USER_BASE_VPN;

uint32_t Va(uint32_t vpn, uint32_t offset = 0)
{
    return (vpn << 12) | offset;
}

struct Env
{
    std::filesystem::path swapPath;
    PhysicalMemory phys;
    MyOS os;
    VirtualMemory vm;

    Env(const std::string& name, uint32_t maxResident, uint32_t interval = 1)
        : swapPath(std::filesystem::temp_directory_path() / ("swap_" + name + ".bin"))
        , phys(PhysicalMemoryConfig{ 64, 4096 })
        , os(phys, 8, maxResident, interval, swapPath)
        , vm(phys, os)
    {
        os.Initialize(vm);
    }
    ~Env()
    {
        std::error_code ec;
        std::filesystem::remove(swapPath, ec);
    }
};

class BadOS : public OSHandler
{
public:
    bool OnPageFault(VirtualMemory& vm, uint32_t, Access, PageFaultReason) override
    {
        (void)vm.Read8(0x800000, Privilege::Supervisor);
        return true;
    }
};

TEST_CASE("MyOS.ZeroFillOnFirstAccess")
{
    Env e("zero", 4);
    e.os.MapRegion(BASE, 4);
    VMUserContext user(e.vm);

    CHECK(user.Read32(Va(BASE, 8)) == 0u);
    CHECK(e.os.GetStats().pageFaults == 1u);
    CHECK(e.os.GetStats().zeroFills == 1u);

    (void)user.Read32(Va(BASE, 12));  
    CHECK(e.os.GetStats().pageFaults == 1u);
}

TEST_CASE("MyOS.DataSurvivesSwap")
{
    Env e("persist", 3);
    e.os.MapRegion(BASE, 8);
    VMUserContext user(e.vm);

    for (uint32_t i = 0; i < 8; i++)
    {
        user.Write32(Va(BASE + i), 100 + i);
    }
    for (uint32_t i = 0; i < 8; i++)
    {
        CHECK(user.Read32(Va(BASE + i)) == 100 + i);
    }
    CHECK(e.os.GetStats().swapWrites > 0u);
    CHECK(e.os.GetStats().swapReads > 0u);
    CHECK(e.os.GetResidentCount() <= 3u);
}

TEST_CASE("MyOS.CleanPageIsNotWrittenToSwap")
{
    Env e("clean", 2);
    e.os.MapRegion(BASE, 4);
    VMUserContext user(e.vm);

    for (uint32_t i = 0; i < 4; i++)
    {
        (void)user.Read8(Va(BASE + i));
    }
    CHECK(e.os.GetStats().evictions == 2u);
    CHECK(e.os.GetStats().dirtyEvictions == 0u);
    CHECK(e.os.GetStats().swapWrites == 0u);
}

TEST_CASE("MyOS.DirtyEvictionCounted")
{
    Env e("dirty", 1);
    e.os.MapRegion(BASE, 3);
    VMUserContext user(e.vm);

    user.Write8(Va(BASE), 1);
    (void)user.Read8(Va(BASE + 1)); 
    (void)user.Read8(Va(BASE + 2));

    CHECK(e.os.GetStats().evictions == 2u);
    CHECK(e.os.GetStats().dirtyEvictions == 1u);
    CHECK(e.os.GetStats().swapWrites == 1u);
}

TEST_CASE("MyOS.AgingEvictsUnusedPage")
{
    Env e("aging", 3, 1);
    e.os.MapRegion(BASE, 4);
    VMUserContext user(e.vm);

    (void)user.Read8(Va(BASE + 0));
    (void)user.Read8(Va(BASE + 1));
    (void)user.Read8(Va(BASE + 2));
    (void)user.Read8(Va(BASE + 0));
    (void)user.Read8(Va(BASE + 1));
    (void)user.Read8(Va(BASE + 3)); 

    uint64_t before = e.os.GetStats().pageFaults;
    (void)user.Read8(Va(BASE + 0));
    (void)user.Read8(Va(BASE + 1));
    CHECK(e.os.GetStats().pageFaults == before); 
    (void)user.Read8(Va(BASE + 2));
    CHECK(e.os.GetStats().pageFaults == before + 1); 
}

TEST_CASE("MyOS.WriteToReadOnlyFails")
{
    Env e("ro", 2);
    e.os.MapRegion(BASE, 1, false);
    VMUserContext user(e.vm);

    CHECK(user.Read8(Va(BASE)) == 0);
    CHECK_THROWS_AS(user.Write8(Va(BASE), 1), std::runtime_error);
    CHECK(e.os.GetStats().protectionFaults >= 1u);
}

TEST_CASE("MyOS.AccessOutsideRegionFails")
{
    Env e("segv", 2);
    e.os.MapRegion(BASE, 1);
    VMUserContext user(e.vm);

    CHECK_THROWS_AS((void)user.Read8(Va(BASE + 100)), std::runtime_error);
    CHECK(e.os.GetStats().invalidFaults >= 1u);
}

TEST_CASE("MyOS.MisalignedAccessFails")
{
    Env e("align", 2);
    e.os.MapRegion(BASE, 1);
    VMUserContext user(e.vm);

    CHECK_THROWS_AS((void)user.Read32(Va(BASE, 2)), std::runtime_error);
}

TEST_CASE("MyOS.PageTablesAreSupervisorOnly")
{
    Env e("kernel", 2);
    VMUserContext user(e.vm);
    VMSupervisorContext sup(e.vm);

    CHECK_THROWS_AS((void)user.Read32(0), std::runtime_error); 
    CHECK_THROWS_AS((void)user.Read32(0x1000), std::runtime_error); 
    CHECK(sup.Read32(0) != 0u);
}
TEST_CASE("MyOS.TwoLevelTables")
{
    Env e("twolevel", 4);
    uint32_t farVpn = BASE + 2048; 
    e.os.MapRegion(BASE, 1);
    e.os.MapRegion(farVpn, 1);
    VMUserContext user(e.vm);

    user.Write32(Va(BASE), 111);
    user.Write32(Va(farVpn), 222);
    CHECK(user.Read32(Va(BASE)) == 111u);
    CHECK(user.Read32(Va(farVpn)) == 222u);
}

TEST_CASE("VirtualMemory.DoubleFaultIsDetected")
{
    PhysicalMemory phys(PhysicalMemoryConfig{ 4, 4096 });
    BadOS os;
    VirtualMemory vm(phys, os);

    CHECK_THROWS_AS((void)vm.Read8(0x1000, Privilege::User), std::runtime_error);

    try
    {
        (void)vm.Read8(0x1000, Privilege::User);
        FAIL("exception expected");
    }
    catch (const std::runtime_error& ex)
    {
        CHECK(std::string(ex.what()).find("double fault") != std::string::npos);
    }
}

TEST_CASE("SwapManager.SlotsAreReused")
{
    Env e("slots", 2);
    VMSupervisorContext sup(e.vm);
    std::filesystem::path path = std::filesystem::temp_directory_path() / "swap_slots_test.bin";
    {
        SwapManager swap(sup, path);
        CHECK(swap.AllocateSlot(5) == 0u);
        CHECK(swap.AllocateSlot(6) == 1u);
        CHECK(swap.AllocateSlot(5) == 0u);
        swap.FreeSlot(5);
        CHECK(swap.AllocateSlot(7) == 0u);
    }
    std::filesystem::remove(path);
}

TEST_CASE("SwapManager.WriteThenRead")
{
    Env e("roundtrip", 4);
    e.os.MapRegion(BASE, 1);
    VMUserContext user(e.vm);
    VMSupervisorContext sup(e.vm);

    user.Write64(Va(BASE, 0), 0x1122334455667788ull);
    user.Write64(Va(BASE, 4088), 0xDEADBEEFCAFEBABEull);

    std::filesystem::path path = std::filesystem::temp_directory_path() / "swap_rt_test.bin";
    {
        SwapManager swap(sup, path);
        uint32_t slot = swap.AllocateSlot(BASE);
        swap.WritePage(slot, BASE);

        user.Write64(Va(BASE, 0), 0);
        user.Write64(Va(BASE, 4088), 0);

        swap.ReadPage(slot, BASE);
        CHECK(user.Read64(Va(BASE, 0)) == 0x1122334455667788ull);
        CHECK(user.Read64(Va(BASE, 4088)) == 0xDEADBEEFCAFEBABEull);
    }
    std::filesystem::remove(path);
}

TEST_CASE("Opt.TextbookExample")
{
    std::vector<uint32_t> s{ 7,0,1,2,0,3,0,4,2,3,0,3,2,1,2,0,1,7,0,1 };
    CHECK(SimulateOpt(s, 3) == 9u);
}

TEST_CASE("Opt.SmallCases")
{
    CHECK(SimulateOpt({}, 3) == 0u);
    CHECK(SimulateOpt({ 1, 1, 1, 1 }, 1) == 1u);
    CHECK(SimulateOpt({ 1, 2, 1, 2 }, 1) == 4u);
    CHECK(SimulateOpt({ 1, 2, 3, 1, 2, 3 }, 3) == 3u);
    CHECK_THROWS_AS(SimulateOpt({ 1 }, 0), std::invalid_argument);
}

TEST_CASE("MyOS.AgingIsNotBetterThanOpt")
{
    Env e("vsopt", 3, 4);
    e.os.MapRegion(BASE, 8);
    VMUserContext user(e.vm);

    std::mt19937 rng(12345);
    for (int i = 0; i < 500; i++)
    {
        uint32_t vpn = BASE + rng() % 8;
        if (rng() % 3 == 0)
        {
            user.Write8(Va(vpn, i % 4096), static_cast<uint8_t>(i));
        }
        else
        {
            (void)user.Read8(Va(vpn, i % 4096));
        }
    }

    OptComparison cmp = e.os.CompareWithOpt();
    CHECK(cmp.references == 500u);
    CHECK(cmp.frames == 3u);
    CHECK(cmp.actualFaults >= cmp.optFaults);
    CHECK_FALSE(e.os.BuildReport().empty());
}