# Pico 2 Hazard3 KVB (RP235xA)

Import `ioc/` into IOcomposer. This is a managed RISC-V application project
using the shared KVB main, benchmark tests, IOsonata UART or USB CDC logging, RISC-V
cycle counter and TaktOS kernel adapter.

For Pico 2 (RP2350A), keep the existing `TaktOS_RP2350_KvbSuite` project.
It uses `IOsonata_RP235xA_RISCV` and `PICO_RP2350A=1`. For RP2350B or
RP2354B, import the [RP235xB project](../TaktOS_RP235xB_KvbSuite/README.md)
instead. Both projects use the same KVB sources and RV32IMAC kernel.

Build the libraries first. For an existing workspace, import the new
package library and clean the application before rebuilding.

| Project | Debug | Release | Release_USB |
|---|---|---|---|
| `IOsonata/RISCV/RPI/RP23/RP235xA/lib/ioc` | `Debug` | `Release` | `Release` |
| `TaktOS/RISCV/rv32/clint/ioc` | `Debug_imac` | `Release_imac` | `Release_imac` |
| `TaktOS/KVB/Targets/RP2350/TaktOS_RP2350_KvbSuite/ioc` | `Debug` | `Release` | `Release_USB` |

Both package libraries use the scripts in `IOsonata/RISCV/RPI/RP23/ldscript`.
The default `gcc_rp2350_riscv.ld` assumes 4 MiB external flash. For RP2354A/B
select `gcc_rp2354_riscv.ld` (2 MiB) under the application linker settings.
Keep the same package library. On a custom board check the 12 MHz crystal,
pin map and board name before recording results.

Keep IOsonata, TaktOS and external as sibling directories. The target uses
pico-sdk's RP2350 register headers. The managed build emits ELF, BIN and UF2;
UF2 conversion uses `Tools/bin/picotool` under the IOcomposer installation.
Copy the UF2 to the Pico 2 BOOTSEL drive.

For USB, flash the `Release_USB` UF2, then capture the native CDC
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

The [complete USB CDC log](results/2026-12-12-release-usb.txt) from Pico 2
(RP2350A, 150 MHz) contains all 12 individual results and the summary:
12 passed, zero failed, unsupported, skipped or invalid. This run predates
the IOsonata package split.

The TIMER0 alarm 0 interrupt probe completed 64 samples with zero trigger
or ISR errors. The average ISR-to-thread latency was 371 cycles (2.47 us).
The average from software trigger to thread was 1,204 cycles (8.03 us),
including alarm setup and HAL dispatch. The longest was 10,617 cycles
(70.78 us) on the first sample.

The sleep test matched the requested kernel tick counts in all 80 samples.
The separate jitter test measured all 28 intervals shorter than their nominal
durations. The largest difference was 39 us for a one-tick request.

## Build validation, 2026-12-12

- Eclipse managed Debug, Release and Release_USB builds with xPack RISC-V
  GCC 15.2.0 produced ELF, BIN and UF2 for both packages with each flash
  script. Link maps confirmed the selected package, flash size and matching
  CLINT profile for all 12 builds.
- IOsonata's linked-image check verified the RISC-V boot block, all 16
  vector jumps, kernel MSIP/MTIP entries and CLINT target data in each ELF.
  The executable RAM segment still produces the existing RWX linker warning.
- The managed configuration checker passed 24 architecture configurations
  and 70 consumer library references across TaktOS and IOsonata.

The earlier CLINT RV32IMAC QEMU regression passed 6,077 checks. Omitting
the target data failed the link as required. No new board run or formal
MC/DC coverage is claimed for the package change.
