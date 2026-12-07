# TaktOS_ESP32C3_KvbSuite

KVB's shared benchmark suite on ESP32-C3-DevKitM-1 with TaktOS and
IOsonata. The project includes the same 12 default tests as the C6 suite:
scheduling, semaphores, mutexes, priority protect, queues, sleep, wake
latency, tick jitter and interrupt-to-thread signaling.

## Build

Use `fix/generic-c3-rv32` in both repositories. Import
`KVB/Targets/ESP32C3/TaktOS_ESP32C3_KvbSuite/ioc` in IOcomposer.
Build the libraries before the application:

| KVB configuration | TaktOS_RV32 configuration | IOsonata_ESP32C3 configuration |
| --- | --- | --- |
| Debug | Debug_imc | Debug |
| Release | Release_imc | Release |

The library projects are `TaktOS/RISCV/rv32/ioc` and
`IOsonata/RISCV/Espressif/ESP32C/ESP32C3/lib/ioc`. Leave them unchecked in
the application's Project References. All objects use `rv32imc_zicsr`,
`ilp32`; C3 cannot use the IMAC TaktOS archive.

Header, archive and linker-script searches use the sibling IOsonata checkout
first, then the existing IOcomposer `iosonata_loc` and `iocomposer_home`
paths. Keep headers and the selected MCU archive at the same revision.
The project uses IOsonata's `gcc_esp32c3.ld`, startup and flat Direct Boot
binary format. No KVB startup or linker script is added.

## Run

Use Release builds for measurements. Flash
`ioc/Release/TaktOS_ESP32C3_KvbSuite.bin` using the same Direct Boot method
as the C3 UART example. Open the USB-to-UART bridge at **1,000,000 baud,
8N1**, then reset the board. UART0 TX is GPIO21; RX is GPIO20.

Capture the complete `[KVB]` output through the final summary. The run
identifies `ESP32-C3-DevKitM-1`, `RV32IMC @ 160 MHz (ESP32-C3)` and
`MPCCR (CSR 0x7E2)`. Throughput cases use 10-second windows; wake tests
use 64 samples per pass. Twelve registered tests do not imply twelve
passing tests: the C3 board result is still pending.

## Ownership

The common KVB entry point, logging, tests and TaktOS adapter are linked
unchanged. The C3 platform file supplies only benchmark identification
and the interrupt probe. It contains no TaktOS API calls or scheduler
initialization; the project selects the TaktOS kernel adapter.

The RV32 TaktOS library supplies `TaktOSTickInit` using IOsonata's
Timer API; IOsonata supplies TIMG0, startup, vectors and interrupt routing. The scheduler reserves FROM_CPU0
and CPU input 3. KVB uses separate FROM_CPU1 (source 51, register
`0x600C002C`) on CPU input 8, level-triggered at priority 4. The probe runs
through IOsonata's ordinary non-nesting interrupt handler, clears its source
and invokes KVB's callback. The HAL keeps the context switch deferred until
that handler returns.

The shared RV32 cycle reader is configured for MPCCR, already enabled by
IOsonata. Do not enable TaktOS wake tracing, which reads the unsupported
standard `mcycle` CSR on C3. Keep the CPU at the default 160 MHz during
measurements. MPCCR measures active cycles and stops in WFI; this project
uses the ordinary TaktOS busy idle loop, not a low-power idle override.

Register references: ESP32-C3 TRM v1.4, performance-counter CSRs in section
1.4, interrupt source table in section 8.2, and register 16.14:
https://documentation.espressif.com/esp32-c3_technical_reference_manual_en.pdf

## Validation

Prior to the shared Timer refactoring, command-line Debug and Release compile/link checks passed with xPack RISC-V
GCC 15.2.0, using the prebuilt IMC kernel and production IOsonata dependency
archives. Final ELF checks confirmed the old HAL tick definition, generic context
entry at vector slot 3, MPCCR reads, all 12 test descriptors and the Direct
Boot header. No atomic instructions or C6 `mideleg` accesses are present.

The maintainer reported a successful build of the preceding C3 integration.
Clean-build IOsonata, TaktOS and the KVB application on the updated branch.
The C3 KVB board run remains pending. The ELF must now contain a strong
TaktOSTickInit from TaktKernelTick.cpp and TaktRiscvIrqInit from IOsonata.
The new Release command-line link passes and vector slot 3 jumps to
MSIP_IRQHandler; the Direct Boot magic and SRAM1 write alias are correct.
A standalone IOsonata C3 link without TaktOS also passes.
