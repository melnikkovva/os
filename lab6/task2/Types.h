#pragma once
#include <cstdint>

enum class Access
{
  Read,
  Write,
};

enum class PageFaultReason {
  NotPresent,
  WriteToReadOnly,
  ExecOnNX,
  UserAccessToSupervisor,
  PhysicalAccessOutOfRange,
  MisalignedAccess,
};

enum class Privilege{User, Supervisor};

struct PTE
{
    uint32_t raw = 0;

    static constexpr uint32_t P   = 1u << 0;   // Present
    static constexpr uint32_t RW  = 1u << 1;   // 1 = Read/Write, 0 = Read-Only
    static constexpr uint32_t US  = 1u << 2;   // 1 = User, 0 = Supervisor
    static constexpr uint32_t A   = 1u << 5;   // Accessed (используем как R)
    static constexpr uint32_t D   = 1u << 6;   // Dirty (используем как M)
    static constexpr uint32_t NX  = 1u << 31;  // No-Execute (учебное поле)

    static constexpr uint32_t FRAME_SHIFT = 12;
    static constexpr uint32_t FRAME_MASK  = 0xFFFFF000u;

    uint32_t GetFrame() const { return (raw & FRAME_MASK) >> FRAME_SHIFT; }
    void     SetFrame(uint32_t fn) { raw = (raw & ~FRAME_MASK) | (fn << FRAME_SHIFT); }
    uint32_t GetRealFrame() const { return GetFrame() & 0x7FFFFu; }
    
    bool IsPresent() const { return raw & P;  }
    void SetPresent(bool v) { raw = v ? (raw | P)  : (raw & ~P); }

    bool IsWritable() const { return raw & RW; }
    void SetWritable(bool v) { raw = v ? (raw | RW) : (raw & ~RW); }

    bool IsUser() const { return raw & US; }
    void SetUser(bool v) { raw = v ? (raw | US) : (raw & ~US); }

    bool IsAccessed() const { return raw & A;  }
    void SetAccessed(bool v) { raw = v ? (raw | A)  : (raw & ~A); }

    bool IsDirty() const { return raw & D;  }
    void SetDirty(bool v) { raw = v ? (raw | D)  : (raw & ~D); }

    bool IsNX() const { return raw & NX; }
    void SetNX(bool v) { raw = v ? (raw | NX) : (raw & ~NX); }
};

struct ReferenceRecord
{
  uint32_t vpn;
  Access access;
  uint64_t time;
};
