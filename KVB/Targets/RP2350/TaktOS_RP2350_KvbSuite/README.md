# Pico 2 Hazard3 KVB

Import `ioc/` into IOcomposer. This is a managed RISC-V application project
using the shared KVB main, benchmark tests, IOsonata UART logging, RISC-V
cycle counter and TaktOS kernel adapter.

Build the libraries first, matching the application's configuration:

| Project | Debug | Release |
|---|---|---|
| `IOsonata/RISCV/RPI/RP23/RP2350/lib/ioc` | `Debug` | `Release` |
| `TaktOS/RISCV/rv32/clint/ioc` | `Debug_imac` | `Release_imac` |
| `TaktOS/KVB/Targets/RP2350/TaktOS_RP2350_KvbSuite/ioc` | `Debug` | `Release` |

Keep IOsonata, TaktOS and external as sibling directories. The target uses
pico-sdk's RP2350 register headers. The managed build emits ELF, BIN and UF2;
UF2 conversion uses `Tools/bin/picotool` under the IOcomposer installation.
Copy the UF2 to the Pico 2 BOOTSEL drive.

UART0: GP0 TX, GP1 RX, common ground, 1,000,000 baud, 8-N-1, DMA enabled.
The benchmark expects the startup default of 150 MHz throughout the run.
Its elapsed time and cycle measurements use `mcycle`; the scheduler tick
is independently clocked from SIO MTIME at 1 MHz, with a 1 kHz tick rate.
Capture the complete `[KVB]` output from a Release build.

The kernel-independent interrupt probe reserves TIMER0 alarm 0 through
IOsonata's timer API. The timer handle remains disabled, so no timed alarm
is armed. Each trigger installs a single-shot callback and forces the
alarm's INTF bit; IOsonata acknowledges it and invokes the callback from
its normal external interrupt handler. IRQ latency includes this trigger
setup and the HAL timer dispatch. TIMER0 alarms 1-3 and all TIMER1 alarms
remain available; the scheduler uses none of them.

IOsonata owns startup and the interrupt table. The target file adds only
benchmark identification and the IRQ probe. No kernel startup, timer API
or scheduler callback is added to the application or HAL.

Scope: Hazard3 core 0, RV32IMAC/ILP32, non-nesting peripheral interrupts.
Pico 2 TaktOS hardware validation is pending. The generic CLINT regression
in QEMU is not a test of RP2350 peripherals.

## Build validation, 2026-12-08

- Eclipse managed Debug and Release builds pass using xPack RISC-V GCC
  15.2.0 and matching precompiled libraries. Both generate ELF/BIN/UF2.
- IOsonata's linked-image check verifies all 16 fixed-width vector jumps,
  the strong kernel MSIP/MTIP destinations, RP2350 target data and the
  RISC-V boot block in both builds. The shared executable-RAM linker
  layout retains its RWX load-segment warning.
- The unchanged CLINT RV32IMAC QEMU regression passes 6,077 checks, zero
  failures. Omitting target data fails the link as required.
- The managed configuration checker passes 24 architecture configurations
  and 58 consumer library references across TaktOS and IOsonata.

No portable kernel or architecture-library source changed, so this work
adds no kernel branch or context-save path requiring new MC/DC coverage.
These checks do not constitute formal MC/DC or Pico 2 hardware validation.
