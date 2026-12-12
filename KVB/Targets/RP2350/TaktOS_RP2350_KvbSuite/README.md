# Pico 2 Hazard3 KVB

Import `ioc/` into IOcomposer. This is a managed RISC-V application project
using the shared KVB main, benchmark tests, IOsonata UART or USB CDC logging, RISC-V
cycle counter and TaktOS kernel adapter.

Build the libraries first, matching the application's configuration:

| Project | Debug | Release |
|---|---|---|
| `IOsonata/RISCV/RPI/RP23/RP235xA/lib/ioc` | `Debug` | `Release` |
| `TaktOS/RISCV/rv32/clint/ioc` | `Debug_imac` | `Release_imac` |
| `TaktOS/KVB/Targets/RP2350/TaktOS_RP2350_KvbSuite/ioc` | `Debug` | `Release` |

Keep IOsonata, TaktOS and external as sibling directories. The target uses
pico-sdk's RP2350 register headers. The managed build emits ELF, BIN and UF2;
UF2 conversion uses `Tools/bin/picotool` under the IOcomposer installation.
Copy the UF2 to the Pico 2 BOOTSEL drive.

For USB, build the application in `Release_USB` with the Release IOsonata and
`Release_imac` TaktOS libraries. Flash the UF2, then capture the native CDC
port on macOS (substitute the port assigned to the board):

```sh
python3 -m serial.tools.miniterm --raw /dev/cu.usbmodem14101 115200 | tee pico2-kvb.log
```

Wait for `Press Enter to start KVB`, then press Enter once. A probe that
only asserts DTR cannot start the kernel. If the terminal missed the prompt,
Enter still works. An automated capture should assert DTR and send CR or LF
once it is reading. The console prints `KVB USB console ready, starting kernel`
before the scheduler starts. Capture from `[KVB] BEGIN RUN` through
`[KVB] SUMMARY` and `[KVB] END RUN`, then press Ctrl+] to quit miniterm.
Reset the board for another run.

USB and UART use buffered IOsonata SysLog. The runner flushes each batch
before the next measurement. If DTR drops, the next USB flush waits for the
port to reopen. Keep the cable connected throughout the run. Data already
sent to the host is not replayed over USB.

UART0 uses GP0 TX, GP1 RX, common ground, 1,000,000 baud, 8-N-1 and DMA.
The UART builds start automatically and print live. With the adapter's TX
wired to GP1, press Enter to replay the log from RAM after the run. An Enter
received during the run is serviced after the summary and END RUN. For timing
measurements, avoid sending input during the tests. Each new request replays
the same run until reset. A TX-only connection requires capture before reset.

The UART history reserves 60,672 bytes for 16 tests with up to 16 metrics
each, including metadata and the summary. A replay reports truncation if
the output exceeds that space. The USB build omits this buffer.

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

## Pico 2 hardware results, 2026-12-12

The Hazard3 `Release_USB` run at 150 MHz reached `[KVB] END RUN` over
USB CDC. KVB reported 12 passes out of 12, with zero failures, unsupported,
skipped or invalid tests. The captured excerpt starts during the mutex tests
and contains nine complete individual results and the suite summary.

The TIMER0 alarm 0 interrupt probe completed 64 samples with zero trigger
or ISR errors. The average ISR-to-thread latency was 393 cycles (2.62 us).
The average from software trigger to thread was 1,237 cycles (8.25 us),
including alarm setup and HAL dispatch. The longest was 10,292 cycles
(68.61 us) on the first sample.

The sleep test matched the requested kernel tick counts in all 80 samples.
The separate jitter test measured all 28 intervals shorter than their nominal
durations. The largest difference was 41 us for a one-tick request.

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
