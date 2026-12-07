# ESP32-C3 with the generic RV32 library

ESP32-C3 uses `RISCV/rv32/ioc`, configurations `Debug_imc` and
`Release_imc`: `rv32imc_zicsr`, `ilp32`. Its context save/restore and
first-thread launch are the same sources used by the other RV32 targets.
There is no C3 kernel fork, startup, vector table or peripheral driver.

Build IOsonata's ESP32C3 MCU library and its `UartPrbsTxTestTaktOS` example
with matching Debug or Release configurations. Place TaktOS and IOsonata
beside each other. The example links the corresponding `_imc` TaktOS
archive and compiles `exemples/uart/uart_prbs_tx_taktos.cpp` unchanged.

The [C3 KVB project](../KVB/Targets/ESP32C3/TaktOS_ESP32C3_KvbSuite/README.md)
uses the same archives and the shared KVB test sources. Its separate
benchmark interrupt probe uses FROM_CPU1; scheduler initialization stays
in the generic RV32 TaktOS library. The console is UART0 at 1,000,000 baud.

IOsonata owns reset, clocks, vectors, interrupt routing and timer devices.
The generic RV32 `TaktOSTickInit` selects TIMG0 through `TimerInit`
and a continuous trigger. The callback calls `TaktKernelTickHandler`.
IOsonata reserves software-interrupt source 50 (FROM_CPU0 at `0x600C0028`) and
CPU input 3. That vector enters the generic `MSIP_IRQHandler` directly,
before any compiler-generated C interrupt prologue. The generic trap
handler acknowledges the source and performs the deferred context switch.
Ordinary interrupts continue through IOsonata's non-nesting C handler.

The HAL interrupt initialization resolves the generic CLINT address at scheduler startup;
the unchanged example needs no chip register in its configuration. An
explicit C3 software-interrupt address is also accepted. Other explicit
addresses and unsupported reference-clock selection stop initialization.
The scheduler owns TIMG0 until reset; TIMG1 remains available to drivers.
IOsonata selects the existing MPP ISR test for C3's machine-mode tasks.

The old `RISCV/esp32c3` implementation has been removed. The legacy RAM
Thread-Metric projects retain their unfinished application-side startup
and adapters and are not runnable examples of this integration.

## Validation

Before the shared Timer refactoring, command-line Debug/Release compile and link checks for UART and KVB use the
existing IOsonata startup and drivers in a separate archive. The maintainer
reports the preceding C3 integration built successfully. KVB's IOcomposer
build and hardware validation remain pending. The generic RV32 QEMU
regression tests scheduling and interrupt
context on the IMC ISA; it does not emulate C3 timers or interrupt routing.

Clean-build both libraries and KVB again for the shared Timer implementation.
