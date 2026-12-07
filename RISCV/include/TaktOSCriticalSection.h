/**---------------------------------------------------------------------------
@file   TaktOSCriticalSection.h

@brief  Generic RISC-V critical section API for TaktOS

This shared header provides the common RISC-V machine-mode interrupt masking
primitives used by TaktOS.  The deferred context-switch trigger
(TaktOSCtxSwitch) is inlined here and writes the configured trigger value to
g_TaktSoftIntReg. TaktOSInit obtains the address and polarity from
the required target data. The selected architecture implements the
interrupt controller and timer; there are no HAL function calls.

No vendor HAL headers are referenced. The arch library compiles standalone
and the final link requires a target-data provider.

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
	saved &= 8u;
	__asm__ volatile ("csrci mstatus, 8\n csrs mstatus, %0" :: "r"(saved) : "memory");
}

TAKT_ALWAYS_INLINE void TaktOSDisableInterrupts(void)
{
    __asm__ volatile ("csrci mstatus, 0x8" ::: "memory");
}

TAKT_ALWAYS_INLINE void TaktOSEnableInterrupts(void)
{
    __asm__ volatile ("csrsi mstatus, 0x8" ::: "memory");
}

extern volatile uint32_t *g_TaktSoftIntReg;
extern uint32_t g_TaktSoftIntTrigVal;
extern volatile uint32_t g_TaktSwitchSequence;
extern uint32_t g_TaktSoftIntClrVal;

TAKT_ALWAYS_INLINE void TaktOSCtxSwitch(void)
{
	*g_TaktSoftIntReg = g_TaktSoftIntTrigVal;
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
}

/* Wait for handler acknowledgement, not MMIO read-back. This also works
 * with write-only or inverted software-interrupt registers. */
#define TAKT_HAS_CTX_SWITCH_BLOCK 1
TAKT_ALWAYS_INLINE void TaktOSCtxSwitchBlock(void)
{
	uint32_t sequence = g_TaktSwitchSequence;
	uint32_t status;

	TaktOSCtxSwitch();
	while (g_TaktSwitchSequence == sequence)
	{
		__asm__ volatile ("csrr %0, mstatus" : "=r"(status));
		if ((status & 8u) == 0u)
		{
			break;
		}
	}
	__asm__ volatile ("" ::: "memory");
}

/* ISR detection is selected by the architecture during initialization. MPP requires a core with user mode, all tasks in M-mode,
 * and non-nesting handlers: a nested mret clears the outer handler's MPP.
 * MIL requires a CLIC. NONE cannot distinguish a nested, MIE-enabled ISR.
 * HAL interrupt entries preserve their own trap state; mscratch is untouched. */
#define TAKT_RISCV_ISR_TEST_NONE 0u
#define TAKT_RISCV_ISR_TEST_MIL  1u
#define TAKT_RISCV_ISR_TEST_MPP  2u

#ifndef TAKT_RISCV_PORT_HAS_IN_ISR
extern uint32_t g_TaktRiscvIsrTest;

TAKT_ALWAYS_INLINE bool TaktOSInIsr(void)
{
	uint32_t value;

	if (g_TaktRiscvIsrTest == TAKT_RISCV_ISR_TEST_NONE)
	{
		return false;
	}
	if (g_TaktRiscvIsrTest == TAKT_RISCV_ISR_TEST_MIL)
	{
		__asm__ volatile ("csrr %0, 0x346" : "=r"(value));
		return (value >> 24) != 0u;
	}
	__asm__ volatile ("csrr %0, mstatus" : "=r"(value));
	return (value & 0x1800u) != 0u;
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
 * (TAKTOS_WAKE_TRACE_ENABLE only). The INTMTX architecture uses MPCCR;
 * CLINT and CLIC retain the standard mcycle CSR. */
TAKT_ALWAYS_INLINE uint32_t TaktOSCycleCount(void)
{
	uint32_t c;

#if defined(TAKT_RV32_INTMTX)
	__asm__ volatile ("csrr %0, 0x7E2" : "=r"(c));
#else
	__asm__ volatile ("csrr %0, mcycle" : "=r"(c));
#endif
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
