#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>
#include <stdexcept>
#include "PhysicalMemory.h"
#include "VirtualMemory.h"
#include "OSHandler.h"
#include "Types.h"

const uint32_t P = PTE::P;
const uint32_t RW = PTE::RW;
const uint32_t US = PTE::US;
const uint32_t A = PTE::A;
const uint32_t D = PTE::D;
const uint32_t NX = PTE::NX;

static void MapPage(PhysicalMemory& pm, uint32_t pdAddress, uint32_t va,
                    uint32_t tableFrame, uint32_t dataFrame,
                    uint32_t pteFlags, uint32_t pdeFlags)
{
    uint32_t pdi = va >> 22;
    uint32_t pti = (va >> 12) & 0x3FF;
    pm.Write32(pdAddress + pdi * 4, (tableFrame << 12) | pdeFlags);
    pm.Write32(tableFrame * 4096 + pti * 4, (dataFrame << 12) | pteFlags);
}

class TestHandler : public OSHandler
{
public:
    int calls = 0;
    uint32_t lastPage = 0;
    Access lastAccess = Access::Read;
    PageFaultReason lastReason = PageFaultReason::NotPresent;

    bool result = false;
    bool mapPage = false;
    PhysicalMemory* memory = nullptr;

    bool OnPageFault(VirtualMemory&, uint32_t page, Access access,
                     PageFaultReason reason) override
    {
        calls++;
        lastPage = page;
        lastAccess = access;
        lastReason = reason;
        if (mapPage)
        {
            MapPage(*memory, 0, page << 12, 1, 10, P | RW | US, P | RW | US);
        }
        return result;
    }
};

static uint32_t GetPde(PhysicalMemory& pm, uint32_t va)
{
    return pm.Read32((va >> 22) * 4);
}
static uint32_t GetPte(PhysicalMemory& pm, uint32_t va)
{
    return pm.Read32(4096 + ((va >> 12) & 0x3FF) * 4);
}

TEST_CASE("PhysicalSize")
{
    PhysicalMemory pm(PhysicalMemoryConfig{4, 4096});
    CHECK(pm.GetSize() == 16384);
    CHECK(pm.Read64(0) == 0);

    PhysicalMemory defaultPm{PhysicalMemoryConfig()};
    CHECK(defaultPm.GetSize() == 1024 * 4096);
}

TEST_CASE("PhysicalReadWrite")
{
    PhysicalMemory pm(PhysicalMemoryConfig{4, 4096});
    pm.Write8(1, 0xAB);
    pm.Write16(2, 0xBEEF);
    pm.Write32(8, 0xDEADBEEF);
    pm.Write64(16, 0x0123456789ABCDEF);
    CHECK(pm.Read8(1) == 0xAB);
    CHECK(pm.Read16(2) == 0xBEEF);
    CHECK(pm.Read32(8) == 0xDEADBEEF);
    CHECK(pm.Read64(16) == 0x0123456789ABCDEF);
}

TEST_CASE("PhysicalLittleEndian")
{
    PhysicalMemory pm(PhysicalMemoryConfig{4, 4096});
    pm.Write32(0, 0x11223344);
    CHECK(pm.Read8(0) == 0x44);
    CHECK(pm.Read8(3) == 0x11);
    CHECK(pm.Read16(0) == 0x3344);
}

TEST_CASE("PhysicalMisaligned")
{
    PhysicalMemory pm(PhysicalMemoryConfig{4, 4096});
    CHECK_THROWS_AS(pm.Read16(1), std::invalid_argument);
    CHECK_THROWS_AS(pm.Read32(2), std::invalid_argument);
    CHECK_THROWS_AS(pm.Read64(4), std::invalid_argument);
    CHECK_THROWS_AS(pm.Write16(1, 0), std::invalid_argument);
    CHECK_THROWS_AS(pm.Write32(2, 0), std::invalid_argument);
    CHECK_THROWS_AS(pm.Write64(4, 0), std::invalid_argument);
}

TEST_CASE("PhysicalOutOfRange")
{
    PhysicalMemory pm(PhysicalMemoryConfig{4, 4096});
    CHECK_THROWS_AS(pm.Read8(16384), std::out_of_range);
    CHECK_THROWS_AS(pm.Read16(16384), std::out_of_range);
    CHECK_THROWS_AS(pm.Read32(16384), std::out_of_range);
    CHECK_THROWS_AS(pm.Read64(16384), std::out_of_range);
    CHECK_THROWS_AS(pm.Write8(16384, 0), std::out_of_range);
    CHECK_THROWS_AS(pm.Write64(16384, 0), std::out_of_range);
    CHECK_THROWS_AS(pm.Read32(0xFFFFFFFC), std::out_of_range);

    pm.Write8(16383, 7);
    CHECK(pm.Read8(16383) == 7);
    pm.Write64(16376, 5);
    CHECK(pm.Read64(16376) == 5);
}

TEST_CASE("SetPageDirectoryAddress")
{
    PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
    TestHandler handler;
    VirtualMemory vm(pm, handler);

    vm.SetPageTableAddress(8192);
    CHECK(vm.GetPageTableAddress() == 8192);
    CHECK_THROWS_AS(vm.SetPageTableAddress(100), std::invalid_argument);
    CHECK(vm.GetPageTableAddress() == 8192);
}

TEST_CASE("Translation")
{
    PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
    TestHandler handler;
    VirtualMemory vm(pm, handler);

    MapPage(pm, 0, 0x5000, 1, 10, P | RW | US, P | RW | US);
    pm.Write32(10 * 4096 + 0x24, 0xCAFEBABE);

    CHECK(vm.Read32(0x5024, Privilege::User) == 0xCAFEBABE);
    vm.Write8(0x5030, 0x5A, Privilege::User);
    CHECK(pm.Read8(10 * 4096 + 0x30) == 0x5A);
    CHECK(handler.calls == 0);
}

TEST_CASE("UserCannotAccessSupervisorPage")
{
    SECTION("PTE without US")
    {
        PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
        TestHandler handler;
        VirtualMemory vm(pm, handler);

        MapPage(pm, 0, 0x1000, 1, 10, P | RW, P | RW | US); 
        CHECK_THROWS_AS(vm.Read32(0x1000, Privilege::User), std::runtime_error);
        CHECK(handler.lastReason == PageFaultReason::UserAccessToSupervisor);
    }

    SECTION("PDE without US")
    {
        PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
        TestHandler handler;
        VirtualMemory vm(pm, handler);

        MapPage(pm, 0, 0x1000, 1, 10, P | RW | US, P | RW); 
        CHECK_THROWS_AS(vm.Read32(0x1000, Privilege::User), std::runtime_error);
        CHECK(handler.lastReason == PageFaultReason::UserAccessToSupervisor);
    }
}

TEST_CASE("WriteToReadOnly")
{
    SECTION("PTE without RW")
    {
        PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
        TestHandler handler;
        VirtualMemory vm(pm, handler);

        MapPage(pm, 0, 0x1000, 1, 10, P | US, P | RW | US); 
        CHECK(vm.Read32(0x1000, Privilege::User) == 0);
        CHECK_THROWS_AS(vm.Write32(0x1000, 1, Privilege::User), std::runtime_error);
        CHECK(handler.lastReason == PageFaultReason::WriteToReadOnly);
        CHECK_THROWS_AS(vm.Write32(0x1000, 1, Privilege::Supervisor), std::runtime_error);
    }

    SECTION("PDE without RW")
    {
        PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
        TestHandler handler;
        VirtualMemory vm(pm, handler);

        MapPage(pm, 0, 0x1000, 1, 10, P | RW | US, P | US); 
        CHECK_THROWS_AS(vm.Write32(0x1000, 1, Privilege::User), std::runtime_error);
        CHECK(handler.lastReason == PageFaultReason::WriteToReadOnly);
    }
}

TEST_CASE("ExecuteOnNX")
{
    SECTION("NX in PTE")
    {
        PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
        TestHandler handler;
        VirtualMemory vm(pm, handler);

        MapPage(pm, 0, 0x1000, 1, 10, P | RW | US | NX, P | RW | US);
        vm.Write8(0x1000, 0x77, Privilege::User);
        CHECK(vm.Read8(0x1000, Privilege::User) == 0x77);
        CHECK_THROWS_AS(vm.Read8(0x1000, Privilege::User, true), std::runtime_error);
        CHECK(handler.lastReason == PageFaultReason::ExecOnNX);
        CHECK_THROWS_AS(vm.Read8(0x1000, Privilege::Supervisor, true), std::runtime_error);
    }

    SECTION("NX in PDE")
    {
        PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
        TestHandler handler;
        VirtualMemory vm(pm, handler);

        MapPage(pm, 0, 0x1000, 1, 10, P | RW | US, P | RW | US | NX);
        CHECK_THROWS_AS(vm.Read8(0x1000, Privilege::User, true), std::runtime_error);
        CHECK(handler.lastReason == PageFaultReason::ExecOnNX);
    }
}

TEST_CASE("ReadSetsAccessed")
{
    PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
    TestHandler handler;
    VirtualMemory vm(pm, handler);

    MapPage(pm, 0, 0x1000, 1, 10, P | RW | US, P | RW | US);
    CHECK(vm.Read32(0x1000, Privilege::User) == 0);
    CHECK((GetPte(pm, 0x1000) & (A | D)) == A);
    CHECK((GetPde(pm, 0x1000) & (A | D)) == A);
}

TEST_CASE("WriteSetsAccessedAndDirty")
{
    PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
    TestHandler handler;
    VirtualMemory vm(pm, handler);

    MapPage(pm, 0, 0x1000, 1, 10, P | RW | US, P | RW | US);
    vm.Write32(0x1000, 1, Privilege::User);
    CHECK((GetPte(pm, 0x1000) & (A | D)) == (A | D));
    CHECK((GetPde(pm, 0x1000) & (A | D)) == (A | D));
}

TEST_CASE("FailedAccessDoesNotSetBits")
{
    PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
    TestHandler handler;
    VirtualMemory vm(pm, handler);

    MapPage(pm, 0, 0x1000, 1, 10, P | US, P | RW | US);
    pm.Write32(10 * 4096, 0x01020304);
    CHECK_THROWS_AS(vm.Write32(0x1000, 0xFFFFFFFF, Privilege::User), std::runtime_error);
    CHECK((GetPte(pm, 0x1000) & (A | D)) == 0);
    CHECK((GetPde(pm, 0x1000) & (A | D)) == 0);
    CHECK(pm.Read32(10 * 4096) == 0x01020304);
}

TEST_CASE("Misaligned")
{
    PhysicalMemory pm(PhysicalMemoryConfig{64, 4096});
    TestHandler handler;
    VirtualMemory vm(pm, handler);

    MapPage(pm, 0, 0x1000, 1, 10, P | RW | US, P | RW | US);
    CHECK_THROWS_AS(vm.Read16(0x1001, Privilege::User), std::runtime_error);
    CHECK(handler.lastReason == PageFaultReason::MisalignedAccess);
    CHECK_THROWS_AS(vm.Read32(0x1002, Privilege::User), std::runtime_error);
    CHECK_THROWS_AS(vm.Read64(0x1004, Privilege::User), std::runtime_error);
    CHECK_THROWS_AS(vm.Write32(0x1001, 0, Privilege::User), std::runtime_error);
    CHECK(handler.calls == 4);
}