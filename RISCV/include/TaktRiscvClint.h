/**---------------------------------------------------------------------------
@file   TaktRiscvClint.h

@brief  RISC-V core-local timer and software interrupt at chip-given addresses

For chips that have the machine timer (mtime, mtimecmp) and the machine
software interrupt of a CLINT, but not at the standard CLINT register layout,
or that keep their own trap vector table.  The weak defaults of
TaktKernelRiscv.cpp only fit the standard layout (MSIP at base, mtimecmp at
base + 0x4000, mtime at base + 0xBFF8) with TaktOS owning mtvec.

The arch library provides the logic (TaktKernelClint.cpp).  A chip supplies
only data: register addresses, trigger values and interrupt numbers.  No
chip-specific code in the library.

Usage, before TaktOSInit() or from TaktHalChipInit(), the hook that
TaktOSInit() calls first (see TaktKernelRiscv.cpp):

    TaktRiscvClintCfg_t clint = {
        .MtimeAddr       = 0x20001808u,   // mtime low word, high at +4
        .MtimecmpAddr    = 0x20001810u,   // mtimecmp low word, high at +4
        .SoftIntAddr     = 0x20001800u,   // software-interrupt register
        .SoftIntTrigVal  = 1u,            // value that triggers
        .SoftIntClrVal   = 0u,            // value that clears
        .SoftIntWait     = 1u,            // register reads back: wait on it
        .TimerCtlAddr    = 0x20001804u,   // optional chip timer control
        .TimerCtlVal     = 0x3u,          // written to TimerCtlAddr
        .MtimeHz         = 0u,            // 0 = use KernClockHz
        .SoftIntId       = 0u,            // 0 = 3
        .TimerIntId      = 0u,            // 0 = 7
        .ChipMtvec       = 1u,            // chip support owns mtvec
        .IsrTest         = TAKT_RISCV_ISR_TEST_MPP,
    };
    TaktRiscvClintConfig(&clint);

    TaktOSCfg_t cfg = { .KernClockHz = ... };   // SoftIntAddr 0: taken from
    TaktOSInit(&cfg);                           // clint.SoftIntAddr

Notes:
 - The values above are the ESP32-C6 numbers (Technical Reference Manual,
   chapter 1.7).  They are an example of the fields, check them against the
   manual of the chip in use.
 - ChipMtvec = 0: TaktOS writes mtvec (direct mode) with TaktArchTrapEntry,
   as the CLINT default does.
 - ChipMtvec = 1: TaktOS does not write mtvec.  The chip support keeps its
   own trap entry or vector table, so its drivers keep working.  The entries
   of the two interrupts must reach TaktArchTrapEntry with every register
   intact.  When the table is out of range of a jal to it, use
   TaktArchTrapEntryT0Saved (see ctx_switch.S).
 - The two interrupts are enabled with mie bit SoftIntId and mie bit
   TimerIntId.  The trap dispatch compares the mcause code with the same
   numbers.
 - The software interrupt must be taken after every other handler has
   returned, it performs the thread switch.  On a plain CLINT this holds as
   long as handlers run with mstatus.MIE clear.
 - IsrTest selects how TaktOSInIsr() tells a handler from a thread, see
   TaktOSCriticalSection.h.
 - SoftIntWait = 1 is right for a register that holds the value written
   until the handler clears it, as CLINT MSIP does.

@author Nguyen Hoan Hoang
@date   Dec 2026

@license

MIT License

Copyright (c) 2026 I-SYST inc. All rights reserved.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

----------------------------------------------------------------------------*/
#ifndef __TAKTRISCVCLINT_H__
#define __TAKTRISCVCLINT_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct __TaktRiscvClintCfg {
    uintptr_t MtimeAddr;       /* mtime low word; high word at +4                */
    uintptr_t MtimecmpAddr;    /* mtimecmp low word; high word at +4             */
    uintptr_t SoftIntAddr;     /* software-interrupt register (32-bit)           */
    uint32_t  SoftIntTrigVal;  /* value written to SoftIntAddr to trigger        */
    uint32_t  SoftIntClrVal;   /* value written to SoftIntAddr to clear          */
    uintptr_t TimerCtlAddr;    /* optional chip timer control register, 0 = none */
    uint32_t  TimerCtlVal;     /* value written to TimerCtlAddr                  */
    uint32_t  MtimeHz;         /* mtime tick rate, 0 = use KernClockHz           */
    uint8_t   SoftIntId;       /* mie bit and mcause code of the machine software
                                * interrupt, 0 = 3                               */
    uint8_t   TimerIntId;      /* mie bit and mcause code of the machine timer
                                * interrupt, 0 = 7                               */
    uint8_t   ChipMtvec;       /* 0 = TaktOS writes mtvec (direct mode) with
                                *     TaktArchTrapEntry.
                                * 1 = the chip support owns mtvec.  Its entries
                                *     for the two interrupts must reach
                                *     TaktArchTrapEntry. */
    uint8_t   IsrTest;         /* TAKT_RISCV_ISR_TEST_xxx, how TaktOSInIsr()
                                * tells a handler from a thread.  See
                                * TaktOSCriticalSection.h */
    uint8_t   SoftIntWait;     /* 1 = the software-interrupt register reads back
                                *     the value written.  A blocking call then
                                *     waits on it until the switch is taken, see
                                *     TaktOSCtxSwitchBlock().
                                * 0 = no wait. */
} TaktRiscvClintCfg_t;

/* Store the configuration and install the tick and trap handling.
 * Call before TaktOSInit().  The two interrupts stay masked in mie until
 * TaktOSStart(). */
void TaktRiscvClintConfig(const TaktRiscvClintCfg_t *pCfg);

#ifdef __cplusplus
}
#endif

#endif // __TAKTRISCVCLINT_H__
