/**---------------------------------------------------------------------------
@file   TaktRiscvClic.h

@brief  Generic RISC-V CLIC target configuration for TaktOS

For chips with a Core-Local Interrupt Controller (CLIC) and a separate
machine timer block, in place of a CLINT.  The arch library provides the
CLIC logic (TaktKernelClic.cpp).  A chip supplies only data: register
addresses, interrupt IDs and trigger values.  No chip-specific code.

Usage, before TaktOSInit():

    TaktRiscvClicCfg_t clic = {
        .ClicBase        = 0xE2000000u,
        .MtimeAddr       = 0xE6000000u,   // mtime low word, high at +4
        .MtimecmpAddr    = 0xE6000008u,   // mtimecmp low word, high at +4
        .SoftIntAddr     = 0xE6000FFCu,   // software-interrupt register
        .SoftIntTrigVal  = 0u,            // value that triggers
        .SoftIntClrVal   = 1u,            // value that clears
        .TimerCtlAddr    = 0x4001A000u,   // optional chip timer control
        .TimerCtlVal     = 0x3u,          // written to TimerCtlAddr
        .MtimeHz         = 0u,            // 0 = use KernClockHz
        .SoftIntId       = 0u,            // 0 = 3
        .TimerIntId      = 0u,            // 0 = 7
        .SoftIntCtl      = 0x1Fu,         // level 1 of 16, lowest: switch last
        .TimerIntCtl     = 0x8Fu,         // level 8 of 16
        .Vectored        = 1u,            // chip support owns mtvec and mtvt
    };
    TaktRiscvClicConfig(&clic);

    TaktOSCfg_t cfg = { .KernClockHz = ..., .SoftIntAddr = clic.SoftIntAddr };
    TaktOSInit(&cfg);

Notes:
 - The values above are the R9A02G021 numbers taken from its hardware
   manual, chapter 2.  Check them against the manual before first use.
 - Vectored = 0: mtvec is put in CLIC mode by TaktOSTickInit (mode bits
   0b11, base from the current mtvec).  TaktArchTrapEntry is 64-byte aligned
   for this.
 - Vectored = 1: TaktOS does not write mtvec.  The chip support keeps its own
   trap entry and vector table, so its drivers keep working.  The table
   entries of the two interrupts jump to TaktArchTrapEntry.
 - clicintctl sets the interrupt level.  A level of 0 may never be taken, so
   give both a non-zero level.  The software interrupt must be the lowest
   level used, it performs the thread switch after every other handler.
 - Interrupt IDs 3 (machine software) and 7 (machine timer) follow the
   CLIC specification.  Override them if the chip numbers them otherwise.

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
#ifndef __TAKTRISCVCLIC_H__
#define __TAKTRISCVCLIC_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct __TaktRiscvClicCfg {
    uintptr_t ClicBase;        /* CLIC base address (cliccfg)                    */
    uintptr_t MtimeAddr;       /* mtime low word; high word at +4                */
    uintptr_t MtimecmpAddr;    /* mtimecmp low word; high word at +4             */
    uintptr_t SoftIntAddr;     /* software-interrupt register (32-bit)           */
    uint32_t  SoftIntTrigVal;  /* value written to SoftIntAddr to trigger        */
    uint32_t  SoftIntClrVal;   /* value written to SoftIntAddr to clear          */
    uintptr_t TimerCtlAddr;    /* optional chip timer control register, 0 = none */
    uint32_t  TimerCtlVal;     /* value written to TimerCtlAddr                  */
    uint32_t  MtimeHz;         /* mtime tick rate, 0 = use KernClockHz           */
    uint16_t  SoftIntId;       /* CLIC ID of machine software interrupt, 0 = 3   */
    uint16_t  TimerIntId;      /* CLIC ID of machine timer interrupt, 0 = 7      */
    uint8_t   SoftIntCtl;      /* clicintctl byte (level) of the software interrupt */
    uint8_t   TimerIntCtl;     /* clicintctl byte (level) of the timer interrupt    */
    uint8_t   Vectored;        /* 0 = TaktOS owns mtvec and takes both interrupts
                                *     non-vectored through TaktArchTrapEntry.
                                * 1 = the chip support owns mtvec and the vector
                                *     table (mtvt).  The two interrupts are hardware
                                *     vectored and the chip vector table entries for
                                *     them must jump to TaktArchTrapEntry. */
} TaktRiscvClicCfg_t;

/* Store the configuration and install the CLIC tick and trap handling.
 * Call before TaktOSInit(). */
void TaktRiscvClicConfig(const TaktRiscvClicCfg_t *pCfg);

#ifdef __cplusplus
}
#endif

#endif // __TAKTRISCVCLIC_H__
