/**---------------------------------------------------------------------------
@file   TaktKernelClint.cpp

@brief  TaktOS RV32 tick and trap dispatch for a core-local timer and
        software interrupt at chip-given addresses

Strong definitions of TaktOSTickInit and TaktHalTrapDispatch for chips that
have the machine timer (mtime, mtimecmp) and the machine software interrupt
of a CLINT, at a register layout other than the standard one, or with a trap
vector table owned by the chip support.  The code is generic: every chip
fact (addresses, trigger values, interrupt numbers) comes from
TaktRiscvClintCfg_t, see TaktRiscvClint.h.

An application that never calls TaktRiscvClintConfig() does not pull this
object out of the library, so standard CLINT builds keep the weak defaults in
TaktKernelRiscv.cpp and CLIC builds keep TaktKernelClic.cpp.

Timer: the interrupt is level type, pending while mtime has passed mtimecmp.
Moving mtimecmp one period ahead drops it.  No pending bit to clear.

Software interrupt: level type, pending while the register holds the trigger
value.  Writing the clear value drops it.

mcause: bit 31 set for an interrupt, the code in the low bits.  The code is
compared with SoftIntId and TimerIntId.  On a chip whose vector table has one
entry per interrupt number, the code is that number.

@author Nguyen Hoan Hoang
@date   Dec 2026
@license MIT  Copyright (c) 2026 I-SYST inc.  All rights reserved.
----------------------------------------------------------------------------*/
#include <stddef.h>
#include <stdint.h>

#include "TaktKernel.h"
#include "TaktOSThread.h"
#include "TaktRiscvClint.h"

extern "C" void TaktKernelTickHandler(void);
extern "C" void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz, TaktOSTickClockSrc_t TickClockSrc,
                               uint32_t TickPriority);
extern "C" int  TaktHalTrapDispatch(void);

/* Shared with TaktKernelRiscv.cpp */
extern "C" uint32_t g_TaktSoftIntTrigVal;
extern "C" uint32_t g_TaktSoftIntClrVal;
extern "C" uint32_t g_TaktSoftIntWait;
extern "C" uint32_t g_TaktMtvecByChip;

#define TAKT_MCAUSE_INT_FLAG        0x80000000u
#define TAKT_MCAUSE_CODE_MASK       0x0000FFFFu

#define TAKT_CLINT_ID_SOFT_DEFAULT  3u
#define TAKT_CLINT_ID_TIMER_DEFAULT 7u

#define TAKT_MSTATUS_MIE            0x00000008u
#define TAKT_MSTATUS_MPP            0x00001800u


static TaktRiscvClintCfg_t s_Clint;
static bool                s_ClintValid  = false;
static uint32_t            s_ClintPeriod = 0u;
static uint32_t            s_SoftCode    = TAKT_CLINT_ID_SOFT_DEFAULT;
static uint32_t            s_TimerCode   = TAKT_CLINT_ID_TIMER_DEFAULT;
static uint32_t            s_MieMask     = 0u;


static inline uint64_t taktClintReadMtime(void)
{
    /* RV32 64-bit read: re-read the high word to detect a carry
     * between the two 32-bit reads. */
    volatile uint32_t *lo = (volatile uint32_t *)s_Clint.MtimeAddr;
    volatile uint32_t *hi = (volatile uint32_t *)(s_Clint.MtimeAddr + 4u);
    uint32_t l, h, h2;
    do {
        h  = *hi;
        l  = *lo;
        h2 = *hi;
    } while (h != h2);
    return ((uint64_t)h << 32) | l;
}

static inline uint64_t taktClintReadMtimecmp(void)
{
    volatile uint32_t *lo = (volatile uint32_t *)s_Clint.MtimecmpAddr;
    volatile uint32_t *hi = (volatile uint32_t *)(s_Clint.MtimecmpAddr + 4u);
    return ((uint64_t)*hi << 32) | *lo;
}

static inline void taktClintWriteMtimecmp(uint64_t v)
{
    volatile uint32_t *lo = (volatile uint32_t *)s_Clint.MtimecmpAddr;
    volatile uint32_t *hi = (volatile uint32_t *)(s_Clint.MtimecmpAddr + 4u);
    /* Set the high word to max first so no spurious match occurs while the
     * low word is being updated. */
    *hi = 0xFFFFFFFFu;
    *lo = (uint32_t)v;
    *hi = (uint32_t)(v >> 32);
}


extern "C" void TaktRiscvClintConfig(const TaktRiscvClintCfg_t *pCfg)
{
    if (pCfg == NULL) {
        return;
    }

    s_Clint     = *pCfg;
    s_SoftCode  = (pCfg->SoftIntId  != 0u) ? pCfg->SoftIntId  : TAKT_CLINT_ID_SOFT_DEFAULT;
    s_TimerCode = (pCfg->TimerIntId != 0u) ? pCfg->TimerIntId : TAKT_CLINT_ID_TIMER_DEFAULT;

    s_ClintValid = (pCfg->MtimeAddr != 0u) && (pCfg->MtimecmpAddr != 0u) &&
                   (s_SoftCode < 32u) && (s_TimerCode < 32u);
    if (!s_ClintValid) {
        return;
    }

    s_MieMask = (1u << s_SoftCode) | (1u << s_TimerCode);

    g_TaktSoftIntTrigVal = pCfg->SoftIntTrigVal;
    g_TaktSoftIntClrVal  = pCfg->SoftIntClrVal;
    if (pCfg->SoftIntAddr != 0u) {
        g_TaktSoftIntAddrDefault = pCfg->SoftIntAddr;
    }
    g_TaktSoftIntWait    = (pCfg->SoftIntWait != 0u) ? 1u : 0u;
    g_TaktMtvecByChip    = (pCfg->ChipMtvec != 0u) ? 1u : 0u;
    g_TaktRiscvIsrTest   = (pCfg->IsrTest <= TAKT_RISCV_ISR_TEST_MPP)
                           ? pCfg->IsrTest : TAKT_RISCV_ISR_TEST_NONE;

    /* The chip start-up may have left the two interrupts enabled.  Keep them
     * masked until TaktOSTickInit(): there is no thread to switch before
     * TaktOSStart(). */
    uint32_t mask = s_MieMask;
    __asm__ volatile ("csrc mie, %0" :: "r"(mask) : "memory");

    if (g_TaktRiscvIsrTest == TAKT_RISCV_ISR_TEST_MPP) {
        /* MPP may read 3 out of reset.  Clear it so that the code running
         * before the first mret is seen as thread context. */
        uint32_t mpp = TAKT_MSTATUS_MPP;
        __asm__ volatile ("csrc mstatus, %0" :: "r"(mpp) : "memory");
    }
}


/* Strong: replaces the CLINT default */
extern "C" void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz,
                               TaktOSTickClockSrc_t TickClockSrc,
                               uint32_t TickPriority)
{
    (void)TickClockSrc;
    (void)TickPriority;   /* The machine timer interrupt has a fixed priority */

    if (!s_ClintValid || TickHz == 0u) {
        return;
    }

    uint32_t clk = (s_Clint.MtimeHz != 0u) ? s_Clint.MtimeHz : KernClockHz;
    uint32_t period = clk / TickHz;
    if (period == 0u) {
        return;
    }

    /* Chip drivers may already run with interrupts enabled.  Mask them for
     * the set-up, so that the timer interrupt cannot be taken half armed. */
    uint32_t mstatus;
    uint32_t mie = TAKT_MSTATUS_MIE;
    __asm__ volatile ("csrrc %0, mstatus, %1" : "=r"(mstatus) : "r"(mie) : "memory");

    s_ClintPeriod = period;

    /* Move the compare value out of reach before the timer is enabled:
     * mtimecmp may hold 0 out of reset, which is a pending interrupt as soon
     * as the timer interrupt is enabled. */
    taktClintWriteMtimecmp(~(uint64_t)0u);

    /* Chip-specific timer enable, for example a counter enable bit */
    if (s_Clint.TimerCtlAddr != 0u) {
        *(volatile uint32_t *)s_Clint.TimerCtlAddr = s_Clint.TimerCtlVal;
    }

    /* Drop a switch request made while the threads were being created.
     * TaktOSStartFirst() loads the highest priority ready thread itself. */
    if (g_TaktSoftIntReg != NULL) {
        *g_TaktSoftIntReg = g_TaktSoftIntClrVal;
    }

    taktClintWriteMtimecmp(taktClintReadMtime() + period);

    /* mstatus.MIE itself is set by the mret of TaktOSStartFirst() */
    uint32_t mask = s_MieMask;
    __asm__ volatile ("csrs mie, %0" :: "r"(mask) : "memory");

    mstatus &= TAKT_MSTATUS_MIE;
    __asm__ volatile ("csrs mstatus, %0" :: "r"(mstatus) : "memory");
}


/* Strong: replaces the CLINT default */
extern "C" int TaktHalTrapDispatch(void)
{
    uint32_t mcause;
    __asm__ volatile ("csrr %0, mcause" : "=r"(mcause));

    if ((mcause & TAKT_MCAUSE_INT_FLAG) == 0u) {
        return 0;   /* exception: leave to the application */
    }

    uint32_t code = mcause & TAKT_MCAUSE_CODE_MASK;

    if (code == s_SoftCode) {
        *g_TaktSoftIntReg = g_TaktSoftIntClrVal;
        return 1;
    }

    if (code == s_TimerCode) {
        /* One period ahead of the previous compare value: no drift.  The
         * interrupt level drops with this write. */
        taktClintWriteMtimecmp(taktClintReadMtimecmp() + s_ClintPeriod);
        TaktKernelTickHandler();
        return 0;   /* the tick handler requests the switch if one is needed,
                     * the software interrupt is taken next */
    }

    return 0;
}
