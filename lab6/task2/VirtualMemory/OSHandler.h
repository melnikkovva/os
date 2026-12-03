#pragma once
#include "VirtualMemory.h"

class VirtualMemory; 

class OSHandler
{
public:
    virtual ~OSHandler() = default;
    virtual bool OnPageFault(VirtualMemory& vm, uint32_t virtualPageNumber,
                            Access access, PageFaultReason reason) = 0;
    // Разместите здесь прочие методы-обработчики, если нужно
    virtual void OnTimerTick(VirtualMemory& vm) {}
};