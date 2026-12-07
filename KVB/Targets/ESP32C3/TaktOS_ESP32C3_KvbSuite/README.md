# TaktOS_ESP32C3_KvbSuite

KVB's shared benchmark suite on ESP32-C3-DevKitM-1 with TaktOS and
IOsonata. The project includes the same 12 default tests as the C6 suite:
scheduling, semaphores, mutexes, priority protect, queues, sleep, wake
latency, tick jitter and interrupt-to-thread signaling.

## Build

Use `fix/generic-c3-rv32` in both repositories. Import
`KVB/Targets/ESP32C3/TaktOS_ESP32C3_KvbSuite/ioc` in IOcomposer.
Build the libraries before the application:

| KVB configuration | TaktOS_RV32_INTMTX configuration | IOsonata_ESP32C3 configuration |
| --- | --- | --- |
| Debug | Debug_imc | Debug |
| Release | Release_imc | Release |

The library projects are `TaktOS/RISCV/rv32/intmtx/ioc` and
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
use 64 samples per pass. The 2026-12-07 Release hardware run passed all twelve tests.

## Ownership

The common KVB entry point, logging, tests and TaktOS adapter are linked
unchanged. The C3 platform file supplies only benchmark identification
and the interrupt probe. It contains no TaktOS API calls or scheduler
initialization; the project selects the TaktOS kernel adapter.

The INTMTX architecture owns the SYSTIMER tick (COMP0, CPU input 9),
and FROM_CPU0 on input 3 for deferred context switching. The HAL
supplies the target data, clocks and vectors. Both TIMG channels remain
available to drivers. KVB uses separate FROM_CPU1 (source 51, CPU input 8)
for its benchmark interrupt probe.

The shared RV32 cycle reader is configured for MPCCR, already enabled by
IOsonata. The INTMTX library also selects MPCCR for its optional wake
trace cycle reads; leave tracing disabled for normal benchmark runs.
Keep the CPU at the default 160 MHz during
measurements. MPCCR measures active cycles and stops in WFI; this project
uses the ordinary TaktOS busy idle loop, not a low-power idle override.

Register references: ESP32-C3 TRM v1.4, performance-counter CSRs in section
1.4, interrupt source table in section 8.2, and register 16.14:
https://documentation.espressif.com/esp32-c3_technical_reference_manual_en.pdf

## Validation

The new command-line Debug and Release compile/link checks with xPack GCC 15.2.0
pass. Vector slots 3 and 9 enter the strong architecture context entry,
Direct Boot magic is correct, and startup writes through the SRAM1 data
alias. The maintainer-reported Release board run after the architecture
refactoring passed 12/12 tests (exact commit not recorded in the log).

### Release hardware result — 2026-12-07

[Complete board log](results/2026-12-07-release.txt): ESP32-C3-DevKitM-1,
RV32IMC at 160 MHz, 1 kHz tick, GCC 15.2.0, size optimization, soft-float,
MPCCR cycle counter. **12 PASS, 0 FAIL, 0 unsupported, 0 skipped, 0 invalid.**

| Throughput (10-second measurements) | Operations/s |
| --- | ---: |
| Cooperative yield | 685,692 |
| Semaphore give/take pairs | 1,368,867 |
| Mutex lock/unlock pairs | 1,241,258 |
| Priority-protect mutex pairs | 627,246 |
| Queue send/receive pairs | 207,908 |

Three scheduling workers differed by at most one yield. Non-owner mutex
unlock was rejected; all 80 sleep-accuracy samples had zero tick error.

| Wake latency | First pass min / avg / max (cycles) | Second pass min / avg / max (cycles) |
| --- | ---: | ---: |
| Semaphore | 329 / 447 / 7,910 | 329 / 329 / 329 |
| Queue | 514 / 760 / 16,274 | 514 / 514 / 514 |
| Mutex | 363 / 779 / 27,022 | 363 / 366 / 590 |

All three first-pass maxima occurred on sample 1. Second-pass mean
latencies were 2.06, 3.21 and 2.29 microseconds respectively. The
64-sample IRQ probe had zero errors: trigger-to-ISR averaged 347 cycles
(2.17 microseconds), ISR-to-thread 527 cycles (3.29 microseconds), total
874 cycles (5.46 microseconds). The total maximum was 20,583 cycles
(128.64 microseconds), also on sample 1. These observations suggest a
first-use effect but do not establish its cause or a worst-case bound.

Cycle-based sleep jitter reported 28 early samples, no late samples,
and maximum absolute jitter of 353 microseconds. Tick-count accuracy
passed; the fractional-tick timing observation is distinct from the
functional result and remains a performance investigation item.
