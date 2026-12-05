/**---------------------------------------------------------------------------
@file   TaktKernelClic.cpp

@brief  TaktOS RV32 generic CLIC tick and trap dispatch

Strong definitions of TaktOSTickInit and TaktHalTrapDispatch for chips with
a Core-Local Interrupt Controller and a memory-mapped machine timer.  The
code is generic: every chip fact (addresses, interrupt IDs, trigger values)
comes from TaktRiscvClicCfg_t, see TaktRiscvClic.h.

An application that never calls TaktRiscvClicConfig() does not pull this
object out of the library, so CLINT builds keep the weak defaults in
TaktKernelRiscv.cpp.

CLIC register layout used (RISC-V CLIC specification, offsets from base):
    clicintip[i]    base + 0x1000 + 4*i        pending, 1 byte
    clicintie[i]    base + 0x1001 + 4*i        enable, 1 byte
    clicintattr[i]  base + 0x1002 + 4*i        shv, trig, 1 byte
    clicintctl[i]   base + 0x1003 + 4*i        level and priority, 1 byte

Vectored = 0: interrupts are taken non-vectored, all of them enter at the
mtvec base (TaktArchTrapEntry).  The edge-latched pending bit is cleared here
because a non-vectored entry does not clear it.

Vectored = 1: the chip support owns mtvec and the vector table.  The two
interrupts are hardware vectored (the CLIC clears the pending bit on entry)
and the chip table entries jump to TaktArchTrapEntry, which reads mcause.

mcause in CLIC mode carries extra state bits (minhv, mpp, mpie, mpil) above
the exception code.  Only bit 31 and bits 15:0 are decoded.

@author Nguyen Hoan Hoang
@date   Dec 2026
@license MIT  Copyright (c) 2026 I-SYST inc.  All rights reserved.
----------------------------------------------------------------------------*/
#include <stddef.h>
#include <stdint.h>

#include "TaktKernel.h"
#include "TaktOSThread.h"
#include "TaktRiscvClic.h"

extern "C" void TaktKernelTickHandler(void);
extern "C" void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz, TaktOSTickClockSrc_t TickClockSrc,
                               uint32_t TickPriority);
extern "C" int  TaktHalTrapDispatch(void);

/* Shared with TaktKernelRiscv.cpp */
extern "C" uint32_t g_TaktSoftIntTrigVal;
extern "C" uint32_t g_TaktSoftIntClrVal;
extern "C" uint32_t g_TaktSoftIntWait;
extern "C" uint32_t g_TaktMtvecByChip;
extern "C" uint32_t g_TaktRiscvIsrTest;

#define TAKT_CLIC_INTIP_OFF         0x1000u
#define TAKT_CLIC_INTIE_OFF         0x1001u
#define TAKT_CLIC_INTATTR_OFF       0x1002u
#define TAKT_CLIC_INTCTL_OFF        0x1003u
#define TAKT_CLIC_INT_STRIDE        4u

/* clicintattr: trig = 01 (positive edge), shv = 0 non-vectored, 1 vectored */
#define TAKT_CLIC_ATTR_NONVEC_EDGE  0x02u
#define TAKT_CLIC_ATTR_VEC_EDGE     0x03u

/* mtvec mode bits for CLIC mode */
#define TAKT_MTVEC_MODE_CLIC        0x3u
#define TAKT_MTVEC_BASE_MASK        (~0x3Fu)

#define TAKT_MCAUSE_INT_FLAG        0x80000000u
#define TAKT_MCAUSE_CODE_MASK       0x0000FFFFu

#define TAKT_CLIC_ID_SOFT_DEFAULT   3u
#define TAKT_CLIC_ID_TIMER_DEFAULT  7u


static TaktRiscvClicCfg_t s_Clic;
static bool               s_ClicValid  = false;
static uint32_t           s_ClicPeriod = 0u;
static uint16_t           s_SoftId     = TAKT_CLIC_ID_SOFT_DEFAULT;
static uint16_t           s_TimerId    = TAKT_CLIC_ID_TIMER_DEFAULT;


static inline volatile uint8_t *taktClicByte(uint32_t off, uint32_t id)
{
    return (volatile uint8_t *)(s_Clic.ClicBase + off + TAKT_CLIC_INT_STRIDE * id);
}

static inline uint64_t taktClicReadMtime(void)
{
    /* RV32 64-bit read: re-read the high word to detect a carry
     * between the two 32-bit reads. */
    volatile uint32_t *lo = (volatile uint32_t *)s_Clic.MtimeAddr;
    volatile uint32_t *hi = (volatile uint32_t *)(s_Clic.MtimeAddr + 4u);
    uint32_t l, h, h2;
    do {
        h  = *hi;
        l  = *lo;
        h2 = *hi;
    } while (h != h2);
    return ((uint64_t)h << 32) | l;
}

static inline uint64_t taktClicReadMtimecmp(void)
{
    volatile uint32_t *lo = (volatile uint32_t *)s_Clic.MtimecmpAddr;
    volatile uint32_t *hi = (volatile uint32_t *)(s_Clic.MtimecmpAddr + 4u);
    return ((uint64_t)*hi << 32) | *lo;
}

static inline void taktClicWriteMtimecmp(uint64_t v)
{
    volatile uint32_t *lo = (volatile uint32_t *)s_Clic.MtimecmpAddr;
    volatile uint32_t *hi = (volatile uint32_t *)(s_Clic.MtimecmpAddr + 4u);
    /* Set the high word to max first so no spurious match occurs while the
     * low word is being updated. */
    *hi = 0xFFFFFFFFu;
    *lo = (uint32_t)v;
    *hi = (uint32_t)(v >> 32);
}

static void taktClicEnableInt(uint32_t id, uint8_t ctl)
{
    *taktClicByte(TAKT_CLIC_INTIE_OFF,   id) = 0u;
    *taktClicByte(TAKT_CLIC_INTATTR_OFF, id) = (s_Clic.Vectored != 0u)
                                               ? TAKT_CLIC_ATTR_VEC_EDGE
                                               : TAKT_CLIC_ATTR_NONVEC_EDGE;
    *taktClicByte(TAKT_CLIC_INTCTL_OFF,  id) = ctl;
    *taktClicByte(TAKT_CLIC_INTIP_OFF,   id) = 0u;
    *taktClicByte(TAKT_CLIC_INTIE_OFF,   id) = 1u;
}


extern "C" void TaktRiscvClicConfig(const TaktRiscvClicCfg_t *pCfg)
{
    if (pCfg == NULL) {
        return;
    }

    s_Clic = *pCfg;
    s_SoftId  = (pCfg->SoftIntId  != 0u) ? pCfg->SoftIntId  : TAKT_CLIC_ID_SOFT_DEFAULT;
    s_TimerId = (pCfg->TimerIntId != 0u) ? pCfg->TimerIntId : TAKT_CLIC_ID_TIMER_DEFAULT;

    g_TaktSoftIntTrigVal = pCfg->SoftIntTrigVal;
    g_TaktSoftIntClrVal  = pCfg->SoftIntClrVal;
    if (pCfg->SoftIntAddr != 0u) {
        g_TaktSoftIntAddrDefault = pCfg->SoftIntAddr;
    }
    g_TaktSoftIntWait    = 0u;   /* read-back of the register is chip specific */
    g_TaktMtvecByChip    = (pCfg->Vectored != 0u) ? 1u : 0u;
    g_TaktRiscvIsrTest   = TAKT_RISCV_ISR_TEST_MIL;   /* a CLIC has mintstatus */

    s_ClicValid = (pCfg->ClicBase != 0u) && (pCfg->MtimeAddr != 0u) &&
                  (pCfg->MtimecmpAddr != 0u);
}


/* Strong: replaces the CLINT default */
extern "C" void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz,
                               TaktOSTickClockSrc_t TickClockSrc,
                               uint32_t TickPriority)
{
    (void)TickClockSrc;
    (void)TickPriority;   /* The tick uses the CLIC default level and priority */

    if (!s_ClicValid || TickHz == 0u) {
        return;
    }

    uint32_t clk = (s_Clic.MtimeHz != 0u) ? s_Clic.MtimeHz : KernClockHz;
    if (clk == 0u) {
        return;
    }

    /* Chip-specific timer enable, for example a clock gate or source select */
    if (s_Clic.TimerCtlAddr != 0u) {
        *(volatile uint32_t *)s_Clic.TimerCtlAddr = s_Clic.TimerCtlVal;
    }

    s_ClicPeriod = clk / TickHz;

    if (s_Clic.Vectored == 0u) {
        /* CLIC mode: keep the base already installed by TaktKernelHandlerAssign,
         * set the mode bits. */
        uint32_t tvec;
        __asm__ volatile ("csrr %0, mtvec" : "=r"(tvec));
        tvec = (tvec & TAKT_MTVEC_BASE_MASK) | TAKT_MTVEC_MODE_CLIC;
        __asm__ volatile ("csrw mtvec, %0" :: "r"(tvec) : "memory");
    }

    taktClicWriteMtimecmp(taktClicReadMtime() + s_ClicPeriod);

    taktClicEnableInt(s_TimerId, s_Clic.TimerIntCtl);
    taktClicEnableInt(s_SoftId,  s_Clic.SoftIntCtl);
}


/* Strong: replaces the CLINT default */
extern "C" int TaktHalTrapDispatch(void)
{
    uint32_t mcause;
    __asm__ volatile ("csrr %0, mcause" : "=r"(mcause));

    if ((mcause & TAKT_MCAUSE_INT_FLAG) == 0u || !s_ClicValid) {
        return 0;   /* exception or unconfigured: leave to the application */
    }

    uint32_t id = mcause & TAKT_MCAUSE_CODE_MASK;

    if (id == s_TimerId) {
        /* Re-arm first so the compare level drops, then clear the latched
         * pending bit.  Clearing first could leave the bit set again by a
         * second edge. */
        taktClicWriteMtimecmp(taktClicReadMtimecmp() + s_ClicPeriod);
        *taktClicByte(TAKT_CLIC_INTIP_OFF, id) = 0u;
        TaktKernelTickHandler();
        return 0;
    }

    if (id == s_SoftId) {
        if (g_TaktSoftIntReg != NULL) {
            *g_TaktSoftIntReg = g_TaktSoftIntClrVal;
        }
        *taktClicByte(TAKT_CLIC_INTIP_OFF, id) = 0u;
        return 1;
    }

    return 0;
}
