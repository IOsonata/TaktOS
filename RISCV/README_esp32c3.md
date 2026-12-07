# ESP32-C3 with the RV32 INTMTX library

Use `RISCV/rv32/intmtx/ioc`, configurations `Debug_imc` and
`Release_imc` (`rv32imc_zicsr`, `ilp32`). C3 cannot use an archive
built with the A extension. The INTMTX implementation is shared with C6.
Only the hardware address and source-ID data differs.

Build IOsonata_ESP32C3 and TaktOS_RV32_INTMTX before the
[shared KVB example](../KVB/Targets/ESP32C3/TaktOS_ESP32C3_KvbSuite/README.md)
or IOsonata UartPrbsTxTestTaktOS. TaktOS owns the SYSTIMER tick and
INTMTX interrupt setup. IOsonata supplies target data and starts the
SYSTIMER peripheral clock; neither library links against the other.
The SYSTIMER comparator 0 uses CPU input 9, source 37, at 16 MHz.
FROM_CPU0 (source 50) uses CPU input 3 as the software context switch.
TIMG0 and TIMG1 remain available to ordinary drivers.
The UART0 console is 1,000,000 baud (GPIO21 TX, GPIO20 RX).

The vector table at 0x40380000 contains direct jumps at slots 3 and 9.
Direct Boot magic remains at flash offset 0; execution starts at
0x42000008. The startup copy writes through SRAM1 data alias 0x3FC80000.
The C3 Release link and vector checks pass. The 2026-12-07 Release
board run passed all 12 KVB tests; see the shared KVB example for
the log and measured performance. The maintainer also confirmed that
IOsonata UartPrbsTxTestTaktOS works on C3 after the refactoring;
receiver statistics were not supplied.
Legacy RAM Thread-Metric projects are not runnable examples of this
integration.
