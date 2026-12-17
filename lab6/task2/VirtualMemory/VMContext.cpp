#include "VMContext.h"

VMContext::VMContext(VirtualMemory& vm, Privilege privilege) : m_vm(&vm), m_privilege(privilege) {}
VirtualMemory& VMContext::GetVM() const noexcept { return *m_vm; }

uint8_t VMContext::Read8(uint32_t a, bool e) const { return m_vm->Read8(a, m_privilege, e); }
uint16_t VMContext::Read16(uint32_t a, bool e) const { return m_vm->Read16(a, m_privilege, e); }
uint32_t VMContext::Read32(uint32_t a, bool e) const { return m_vm->Read32(a, m_privilege, e); }
uint64_t VMContext::Read64(uint32_t a, bool e) const { return m_vm->Read64(a, m_privilege, e); }
void VMContext::Write8(uint32_t a, uint8_t v) { m_vm->Write8(a, v, m_privilege); }
void VMContext::Write16(uint32_t a, uint16_t v) { m_vm->Write16(a, v, m_privilege); }
void VMContext::Write32(uint32_t a, uint32_t v) { m_vm->Write32(a, v, m_privilege); }
void VMContext::Write64(uint32_t a, uint64_t v) { m_vm->Write64(a, v, m_privilege); }

void VMSupervisorContext::SetPageTableAddress(uint32_t pa) { GetVM().SetPageTableAddress(pa); }
uint32_t VMSupervisorContext::GetPageTableAddress() const noexcept { return GetVM().GetPageTableAddress(); }