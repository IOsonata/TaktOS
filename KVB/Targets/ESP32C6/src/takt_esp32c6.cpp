/**---------------------------------------------------------------------------
@file   takt_esp32c6.cpp

@brief  TaktOS board glue for the ESP32-C6, see takt_esp32c6.h

@license MIT  Copyright (c) 2026 I-SYST inc.  All rights reserved.
----------------------------------------------------------------------------*/
#include <stdint.h>

#include "esp32xx.h"
#include "coredev/system_core_clock.h"
#include "TaktOSCriticalSection.h"
#include "TaktRiscvClint.h"
#include "takt_esp32c6.h"

/* takt_esp32c6_vectors.S */
extern "C" void TaktEsp32c6VectorTable(void);

#define TAKT_ESP32C6_MTVEC_VECTORED     1u

static bool s_InitDone = false;

extern "C" bool TaktEsp32c6Init(uint32_t MtimeHz)
{
    uintptr_t table = (uintptr_t)TaktEsp32c6VectorTable;

    if ((table & 0xFFu) != 0u) {
        return false;
    }

    s_InitDone = true;

    TaktRiscvClintCfg_t clint = {};

    clint.MtimeAddr      = ESP32_CLINT_M_BASE + TAKT_ESP32C6_MTIME_OFF;
    clint.MtimecmpAddr   = ESP32_CLINT_M_BASE + TAKT_ESP32C6_MTIMECMP_OFF;
    clint.SoftIntAddr    = ESP32_CLINT_M_BASE + TAKT_ESP32C6_MSIP_OFF;
    clint.SoftIntTrigVal = 1u;
    clint.SoftIntClrVal  = 0u;
    clint.SoftIntWait    = 1u;      /* MSIP is read/write */
    clint.TimerCtlAddr   = ESP32_CLINT_M_BASE + TAKT_ESP32C6_MTIMECTL_OFF;
    clint.TimerCtlVal    = TAKT_ESP32C6_MTIMECTL_MTCE | TAKT_ESP32C6_MTIMECTL_MTIE;
    clint.MtimeHz        = MtimeHz;     /* 0: TaktOSCfg_t.KernClockHz */
    clint.SoftIntId      = TAKT_ESP32C6_INT_SOFT;
    clint.TimerIntId     = TAKT_ESP32C6_INT_TIMER;
    clint.ChipMtvec      = 1u;      /* the table below, TaktOS leaves mtvec alone */
    clint.IsrTest        = TAKT_RISCV_ISR_TEST_MPP;     /* the core has user mode */

    /* The core has user mode.  Keep the two kernel interrupts in machine
     * mode whatever the boot ROM left in mideleg: a delegated interrupt is
     * never pending in machine mode. */
    uint32_t deleg = (1u << TAKT_ESP32C6_INT_SOFT) | (1u << TAKT_ESP32C6_INT_TIMER);
    __asm__ volatile ("csrc mideleg, %0" :: "r"(deleg) : "memory");

    /* Masks the two interrupts in mie.  They are enabled by TaktOSStart(). */
    TaktRiscvClintConfig(&clint);

    /* Replace the IOsonata table.  Entries 3 and 7 are the only difference
     * and both are masked now, so the switch is safe with interrupts on.
     * Mask them anyway for the write itself. */
    uint32_t state = TaktOSEnterCritical();
    uintptr_t mtvec = table | TAKT_ESP32C6_MTVEC_VECTORED;
    __asm__ volatile ("csrw mtvec, %0" :: "r"(mtvec) : "memory");
    TaktOSExitCritical(state);

    return true;
}

/* Called by TaktOSInit().  An application that has not called
 * TaktEsp32c6Init() itself gets the default set-up: MTIME at the rate given
 * as TaktOSCfg_t.KernClockHz, which is the CPU clock. */
extern "C" void TaktHalChipInit(void)
{
    if (!s_InitDone) {
        (void)TaktEsp32c6Init(0u);
    }
}

extern "C" uintptr_t TaktEsp32c6SoftIntAddr(void)
{
    return ESP32_CLINT_M_BASE + TAKT_ESP32C6_MSIP_OFF;
}

extern "C" uint32_t TaktEsp32c6CoreClock(void)
{
    return SystemCoreClockGet();
}
