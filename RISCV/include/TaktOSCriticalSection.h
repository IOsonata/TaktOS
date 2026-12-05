/**---------------------------------------------------------------------------
@file   TaktOSCriticalSection.h

@brief  Generic RISC-V critical section API for TaktOS

This shared header provides the common RISC-V machine-mode interrupt masking
primitives used by TaktOS.  The deferred context-switch trigger
(TaktOSCtxSwitch) is inlined here and writes 1 to the address held in the
global pointer g_TaktSoftIntReg, which is initialized once by TaktOSInit()
from its SoftIntAddr parameter.  No build macros, no weak symbol overrides,
no preprocessor - the user passes the chip's software-interrupt register
address explicitly at init.

No vendor HAL is referenced here.  The arch library compiles standalone
and the user's application supplies the address from its board / chip
configuration when calling TaktOSInit().

@author Nguyen Hoan Hoang
@date   Apr. 2026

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
#ifndef __TAKTOSCRRITICALSECTION_H__
#define __TAKTOSCRRITICALSECTION_H__

#include <stdint.h>
#include <stdbool.h>
#include "TaktCompiler.h"

#ifdef __cplusplus
extern "C" {
#endif

TAKT_ALWAYS_INLINE uint32_t TaktOSEnterCritical(void)
{
    uint32_t mstatus;
    __asm__ volatile (
        "csrr %0, mstatus   \n"
        "csrci mstatus, 0x8 \n"
        : "=r"(mstatus) :: "memory"
    );
    return mstatus;
}

TAKT_ALWAYS_INLINE void TaktOSExitCritical(uint32_t saved)
{
    __asm__ volatile (
        "csrw mstatus, %0"
        :: "r"(saved) : "memory"
    );
}

TAKT_ALWAYS_INLINE void TaktOSDisableInterrupts(void)
{
    __asm__ volatile ("csrci mstatus, 0x8" ::: "memory");
}

TAKT_ALWAYS_INLINE void TaktOSEnableInterrupts(void)
{
    __asm__ volatile ("csrsi mstatus, 0x8" ::: "memory");
}

/* Deferred context-switch request - inline write of 1 to the chip's
 * software-interrupt trigger register.
 *
 * g_TaktSoftIntReg is set once by TaktOSInit() from Cfg->SoftIntAddr.
 * Per-chip examples (in the application's TaktOSCfg_t):
 *     CLINT-based (FE310, BL616):
 *         .SoftIntAddr = 0x02000000u,    // standard CLINT MSIP
 *     GD32VF103 (CLINT at non-standard base):
 *         .SoftIntAddr = 0xD1000000u,
 *     ESP32-C3 (no CLINT, uses INTMTX-routed SYSTEM register):
 *         .SoftIntAddr = 0x600C0014u,    // SYSTEM_CPU_INTR_FROM_CPU_0
 *     ESP32-C6 (CLINT registers at a chip-specific layout, see
 *     TaktRiscvClint.h):
 *         .SoftIntAddr = 0x20001800u,    // MSIP
 *
 * Hot-path cost is one load of the global pointer + one store to MMIO
 * (~3-4 cy), fully inlined at every call site.  Called from TaktReadyTask /
 * TaktBlockTask whenever a higher-priority task becomes runnable or the
 * running task blocks.
 *
 * Pre-condition: TaktOSInit() has been called.  TaktOS APIs are not valid
 * before init in any case, so this constraint is no stronger than the
 * existing one.
 */
extern volatile uint32_t *g_TaktSoftIntReg;

/* Value written to g_TaktSoftIntReg to trigger the software interrupt, and
 * the value written to clear it.  Defaults are 1 and 0 (CLINT MSIP).  A chip
 * whose register has other semantics sets them through TaktRiscvClicConfig()
 * or TaktRiscvClintConfig() (see TaktRiscvClic.h, TaktRiscvClint.h).  Cost
 * over a constant store: one extra load. */
extern uint32_t g_TaktSoftIntTrigVal;
extern uint32_t g_TaktSoftIntClrVal;

TAKT_ALWAYS_INLINE void TaktOSCtxSwitch(void)
{
    *g_TaktSoftIntReg = g_TaktSoftIntTrigVal;
}

/* Switch request from a blocking path: trigger, then wait until the software
 * interrupt has been taken.
 *
 * A blocking slow path reads its wake result (WakeReason, ...) right after
 * the request.  The core recognises the interrupt some instructions after
 * the store to the trigger register, so without a wait the thread reads the
 * result before it has blocked.  Same purpose as the DSB + ISB of the
 * Cortex-M ports.
 *
 * The trap dispatch writes the clear value before it switches, so the
 * register holds the trigger value exactly while the request is pending.
 * The wait ends as well when interrupts are masked: the request is then
 * taken when the caller unmasks them, as before.
 *
 * g_TaktSoftIntWait is 1 when the register reads back what was written
 * (CLINT MSIP).  A chip configuration sets it to 0 when that is not known,
 * the call is then a plain TaktOSCtxSwitch(). */
extern uint32_t g_TaktSoftIntWait;

#define TAKT_HAS_CTX_SWITCH_BLOCK   1

TAKT_ALWAYS_INLINE void TaktOSCtxSwitchBlock(void)
{
    volatile uint32_t *reg = g_TaktSoftIntReg;
    uint32_t trig = g_TaktSoftIntTrigVal;

    *reg = trig;

    if (g_TaktSoftIntWait != 0u) {
        while (*reg == trig) {
            uint32_t mstatus;
            __asm__ volatile ("csrr %0, mstatus" : "=r"(mstatus));
            if ((mstatus & 0x8u) == 0u) {
                break;
            }
        }
    }
    __asm__ volatile ("" ::: "memory");
}

/* Interrupt context test.
 *
 * Plain RISC-V has no architectural equivalent to Cortex-M's IPSR, so the
 * default returns false and the blocking APIs treat the caller as a thread.
 * g_TaktRiscvIsrTest selects a test when the chip offers one.  It is set by
 * the chip configuration call, never by the application:
 *
 * TAKT_RISCV_ISR_TEST_MIL
 *   A CLIC provides mintstatus (CSR 0x346) whose mil field (bits 31:24) is
 *   the level of the interrupt being served, 0 in thread context.  Set by
 *   TaktRiscvClicConfig().
 *
 * TAKT_RISCV_ISR_TEST_MPP
 *   For a core that implements user mode and runs everything in machine
 *   mode.  A trap sets mstatus.MPP to the mode it came from, machine (3).
 *   mret sets MPP to the least privileged mode, user (0).  Every thread is
 *   entered by mret, so MPP reads 0 in a thread and 3 in a handler.  It does
 *   not work on a machine-mode-only core, where MPP always reads 3.
 *   Selected through TaktRiscvClintCfg_t.IsrTest.
 *
 * A port with another way to know can define TAKT_RISCV_PORT_HAS_IN_ISR=1
 * and supply its own TaktOSInIsr(). */
#define TAKT_RISCV_ISR_TEST_NONE    0u
#define TAKT_RISCV_ISR_TEST_MIL     1u
#define TAKT_RISCV_ISR_TEST_MPP     2u

#ifndef TAKT_RISCV_PORT_HAS_IN_ISR
extern uint32_t g_TaktRiscvIsrTest;

TAKT_ALWAYS_INLINE bool TaktOSInIsr(void)
{
    uint32_t test = g_TaktRiscvIsrTest;

    if (test == TAKT_RISCV_ISR_TEST_NONE) {
        return false;
    }

    uint32_t v;

    if (test == TAKT_RISCV_ISR_TEST_MIL) {
        __asm__ volatile ("csrr %0, 0x346" : "=r"(v));
        return (v >> 24) != 0u;
    }

    __asm__ volatile ("csrr %0, mstatus" : "=r"(v));
    return (v & 0x1800u) != 0u;
}
#endif

/* Returns true when TaktOSThreadYield() must not rotate the run queue now:
 * interrupts are masked (mstatus.MIE clear, which includes a trap handler
 * running with nesting disabled), or the port reports interrupt context
 * through TaktOSInIsr().  The yield is then deferred to the next tick. */
TAKT_ALWAYS_INLINE bool TaktOSYieldMustDefer(void)
{
    uint32_t mstatus;
    __asm__ volatile ("csrr %0, mstatus" : "=r"(mstatus));
    return ((mstatus & 0x8u) == 0u) || TaktOSInIsr();
}

/* Free-running CPU cycle counter for the wake-trace diagnostics
 * (TAKTOS_WAKE_TRACE_ENABLE only).  Reads the low word of the mcycle CSR. */
TAKT_ALWAYS_INLINE uint32_t TaktOSCycleCount(void)
{
    uint32_t c;
    __asm__ volatile ("csrr %0, mcycle" : "=r"(c));
    return c;
}

/* First-task launcher, defined in ctx_switch.S.  Loads the initial frame
 * built by TaktKernelStackInit() and issues mret to enter the highest
 * priority ready task.  Never returns. */
void TaktOSStartFirst(void);

#ifdef __cplusplus
}
#endif

#endif // __TAKTOSCRRITICALSECTION_H__
