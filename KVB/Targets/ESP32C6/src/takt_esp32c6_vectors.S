/**---------------------------------------------------------------------------
@file   takt_esp32c6_vectors.S

@brief  ESP32-C6 trap vector table for TaktOS

mtvec of the ESP32-C6 is vectored only.  CPU interrupt n enters at
table + 4 * n, exceptions enter at the table base.  The table base must be
256-byte aligned.

Entries 3 (machine software interrupt) and 7 (machine timer) go to the TaktOS
trap entry, which saves the whole thread frame.  Every other entry goes to
RISCV_TrapHandler of the IOsonata ESP32-C6 support, as in the IOsonata table.

The table is in executable RAM, like the IOsonata one.  The kernel is in
flash, 0x42000000 against 0x40808000, out of range of a jal.  A far jump
needs a scratch register, so the entry first does what TaktArchTrapEntry
starts with (allocate the frame, store t0), then jumps through t0 to
TaktArchTrapEntryT0Saved.  See RISCV/rv32/src/ctx_switch.S.

@license MIT  Copyright (c) 2026 I-SYST inc.  All rights reserved.
----------------------------------------------------------------------------*/
#include "port_rv32.h"

        .extern RISCV_TrapHandler
        .extern TaktArchTrapEntryT0Saved

        .section .iram.text.TaktEsp32c6Vectors, "ax", @progbits
        .option push
        .option norvc                   /* every entry is 4 bytes */
        .balign 256
        .global TaktEsp32c6VectorTable
        .type   TaktEsp32c6VectorTable, @function
TaktEsp32c6VectorTable:
        j       RISCV_TrapHandler       /*  0  exceptions                    */
        j       RISCV_TrapHandler       /*  1                                */
        j       RISCV_TrapHandler       /*  2                                */
        j       TaktEsp32c6KernelEntry  /*  3  machine software interrupt    */
        j       RISCV_TrapHandler       /*  4                                */
        j       RISCV_TrapHandler       /*  5                                */
        j       RISCV_TrapHandler       /*  6                                */
        j       TaktEsp32c6KernelEntry  /*  7  machine timer interrupt       */
        .rept   24
        j       RISCV_TrapHandler       /*  8..31                            */
        .endr
        .size   TaktEsp32c6VectorTable, . - TaktEsp32c6VectorTable
        .option pop

        .type   TaktEsp32c6KernelEntry, @function
TaktEsp32c6KernelEntry:
        addi    sp, sp, -FRAME_SIZE
        sw      t0, FRAME_T0(sp)
        lui     t0, %hi(TaktArchTrapEntryT0Saved)
        jr      %lo(TaktArchTrapEntryT0Saved)(t0)
        .size   TaktEsp32c6KernelEntry, . - TaktEsp32c6KernelEntry

        .end
