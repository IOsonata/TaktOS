/**---------------------------------------------------------------------------
@file   takt_r9a02g021.cpp

@brief  TaktOS board glue for the R9A02G021, see takt_r9a02g021.h

@license MIT  Copyright (c) 2026 I-SYST inc.  All rights reserved.
----------------------------------------------------------------------------*/
#include <stdint.h>

#include "r9a02g021.h"
#include "system_r9a02.h"
#include "TaktRiscvClic.h"
#include "takt_r9a02g021.h"

extern "C" void TaktArchTrapEntry(void);

/* Vector table entries of the IOsonata R9A02G021 support.  They replace the
 * weak entries of Vectors_R9A02.c.  The CLIC clears the pending bit on a
 * hardware vectored entry.  TaktArchTrapEntry saves the frame, reads mcause
 * and dispatches. */
extern "C" __attribute__((naked, used)) void MSIP_IRQHandler(void)
{
    __asm__ volatile ("j TaktArchTrapEntry");
}

extern "C" __attribute__((naked, used)) void MTIP_IRQHandler(void)
{
    __asm__ volatile ("j TaktArchTrapEntry");
}

extern "C" void TaktR9a02ClicInit(void)
{
    TaktRiscvClicCfg_t clic = {};

    clic.ClicBase       = R9A02_CLIC_BASE;
    clic.MtimeAddr      = R9A02_IMT_BASE;
    clic.MtimecmpAddr   = R9A02_IMT_BASE + 0x008u;
    clic.SoftIntAddr    = R9A02_IMT_BASE + 0xFFCu;
    clic.SoftIntTrigVal = 0u;      /* MSIP: 0 raises the interrupt */
    clic.SoftIntClrVal  = 1u;      /* MSIP: 1 clears it */
    clic.TimerCtlAddr   = R9A02_CPU_AUX_BASE;   /* MACTCR */
    clic.TimerCtlVal    = R9A02_MACTCR_ENABLE | R9A02_MACTCR_CLOCKSOURCE;
    clic.MtimeHz        = SystemCoreClock;      /* clock source is the CPU clock */
    clic.SoftIntId      = R9A02_CLIC_ID_MSIP;
    clic.TimerIntId     = R9A02_CLIC_ID_MTIP;
    clic.SoftIntCtl     = TAKT_R9A02_SOFTINT_CTL;
    clic.TimerIntCtl    = TAKT_R9A02_TIMERINT_CTL;
    clic.Vectored       = 1u;

    TaktRiscvClicConfig(&clic);
}

extern "C" uintptr_t TaktR9a02SoftIntAddr(void)
{
    return R9A02_IMT_BASE + 0xFFCu;
}

extern "C" uint32_t TaktR9a02CoreClock(void)
{
    return SystemCoreClock;
}
