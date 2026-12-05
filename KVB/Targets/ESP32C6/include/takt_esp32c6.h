/**---------------------------------------------------------------------------
@file   takt_esp32c6.h

@brief  TaktOS board glue for the ESP32-C6 (core-local timer and software
        interrupt, chip vector table)

The ESP32-C6 HP core has the machine timer and the machine software interrupt
of a CLINT, at a register layout of its own:

    MSIP        0x20001800   write 1 raises CPU interrupt 3, 0 clears it
    MTIMECTL    0x20001804   bit 0 counter enable, bit 1 interrupt enable
    MTIME       0x20001808   64 bits
    MTIMECMP    0x20001810   64 bits, CPU interrupt 7 while MTIME is above it

mtvec is vectored only: CPU interrupt n enters at table + 4 * n, exceptions at
the table base, and mcause holds n.  The IOsonata start-up installs a table
whose 32 entries all go to its own handler.  That handler saves the caller
saved registers only, which is right for a driver interrupt and not enough to
switch threads.

This glue supplies a second table, the same as the IOsonata one except for
entries 3 and 7, which go to the TaktOS trap entry.  Every other interrupt
and every exception still reaches the IOsonata handler, so the IOsonata
drivers keep working.  It also fills the chip data of the RV32 library
(TaktRiscvClintCfg_t).

Values come from the ESP32-C6 Technical Reference Manual v1.2, chapters 1.6
and 1.7, and from the register headers of ESP-IDF (soc/esp32c6/register/soc/
clint_reg.h).  Verified on an ESP32-C6-DevKitC-1 with the KVB suite, see
TaktOS_ESP32C6_KvbSuite/README.md.

@license MIT  Copyright (c) 2026 I-SYST inc.  All rights reserved.
----------------------------------------------------------------------------*/
#ifndef __TAKT_ESP32C6_H__
#define __TAKT_ESP32C6_H__

#include <stdint.h>
#include <stdbool.h>

/// Core-local interrupt registers, offsets from ESP32_CLINT_M_BASE
#define TAKT_ESP32C6_MSIP_OFF           0x00u
#define TAKT_ESP32C6_MTIMECTL_OFF       0x04u
#define TAKT_ESP32C6_MTIME_OFF          0x08u
#define TAKT_ESP32C6_MTIMECMP_OFF       0x10u

#define TAKT_ESP32C6_MTIMECTL_MTCE      (1u << 0)   //!< counter enable
#define TAKT_ESP32C6_MTIMECTL_MTIE      (1u << 1)   //!< timer interrupt enable

/// CPU interrupt numbers of the two core-local machine interrupts.  They are
/// the mie bit, the vector table entry and the mcause code.
#define TAKT_ESP32C6_INT_SOFT           3u
#define TAKT_ESP32C6_INT_TIMER          7u

#ifdef __cplusplus
extern "C" {
#endif

/// Install the TaktOS vector table and fill the chip data of the RV32
/// library.  Returns false if the vector table is not where the CPU needs it
/// (256-byte aligned), nothing is changed then.
///
/// An application does not have to call it: TaktOSInit() does, through
/// TaktHalChipInit(), with MtimeHz 0.  Call it before TaktOSInit() only to
/// give another MTIME rate.
///
/// MtimeHz is the rate of MTIME in Hz, 0 for TaktOSCfg_t.KernClockHz.  MTIME
/// counts at the CPU clock.
bool TaktEsp32c6Init(uint32_t MtimeHz);

/// Software-interrupt register address.  TaktOSCfg_t.SoftIntAddr may be left
/// 0, the chip data supplies this address.
uintptr_t TaktEsp32c6SoftIntAddr(void);

/// Core clock in Hz, pass as TaktOSCfg_t.KernClockHz
uint32_t TaktEsp32c6CoreClock(void);

#ifdef __cplusplus
}
#endif

#endif // __TAKT_ESP32C6_H__
