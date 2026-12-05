/**---------------------------------------------------------------------------
@file   takt_r9a02g021.h

@brief  TaktOS board glue for the R9A02G021 (CLIC, machine timer)

The IOsonata R9A02G021 support owns mtvec and the hardware vectored table at
mtvt.  This glue supplies the two vector entries TaktOS needs (machine
software interrupt, CLIC ID 3, and machine timer interrupt, CLIC ID 7) and
fills the generic CLIC configuration of the RV32 library.

Values come from the R9A02G021 User's Manual, chapter 2.5.  They are not yet
verified on silicon, the bring-up test exists to verify them.

@license MIT  Copyright (c) 2026 I-SYST inc.  All rights reserved.
----------------------------------------------------------------------------*/
#ifndef __TAKT_R9A02G021_H__
#define __TAKT_R9A02G021_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/// clicintctl bytes: level in bits 7:4, sub-priority bits set.
/// The software interrupt is the lowest level in use, so the thread switch
/// runs after every other interrupt handler has returned.
#define TAKT_R9A02_SOFTINT_CTL      0x1Fu       //!< level 1
#define TAKT_R9A02_TIMERINT_CTL     0x8Fu       //!< level 8

/// Fill the CLIC configuration of the RV32 library.  Call before TaktOSInit().
/// SystemCoreClock must be valid (the library startup sets it).
void TaktR9a02ClicInit(void);

/// Software-interrupt register address, pass as TaktOSCfg_t.SoftIntAddr
uintptr_t TaktR9a02SoftIntAddr(void);

/// Core clock in Hz, pass as TaktOSCfg_t.KernClockHz
uint32_t TaktR9a02CoreClock(void);

#ifdef __cplusplus
}
#endif

#endif // __TAKT_R9A02G021_H__
