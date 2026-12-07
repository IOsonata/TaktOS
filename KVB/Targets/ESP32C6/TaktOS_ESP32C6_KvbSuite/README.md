# TaktOS_ESP32C6_KvbSuite

KVB benchmark and validation suite running on TaktOS (RV32 port, IOsonata
Timer for the scheduler tick) for the Espressif ESP32-C6-DevKitC-1. The suite
validates the tick, thread switching and ISR API behavior on the board.

## Board

| Item | Value |
| --- | --- |
| MCU | ESP32-C6 (HP core) |
| Core | RV32IMAC, no FPU, machine and user mode |
| Clock | 160 MHz (40 MHz crystal, PLL, IOsonata default) |
| Data RAM | 377 KB at 0x40810000, executable RAM 32 KB at 0x40808000 |
| Console | UART0 TX GPIO16 / RX GPIO17, on-board USB-to-UART bridge, 115200 8N1 |
| LEDs | not used |

## Application sources

The project links the reusable TaktOS_RV32 archive and the IOsonata MCU
archive. Its platform source defines the existing `TaktOSTickInit` and
`TaktKernelHandlerAssign` functions. The former uses IOsonata's Timer API;
the latter selects ISR detection and software-interrupt polarity. The
portable `TaktOSCfg_t` is unchanged.

## Dependencies

Build these in the same configuration (Debug or Release) first:

- `IOsonata_ESP32C6`: `IOsonata/RISCV/Espressif/ESP32C/ESP32C6/lib/ioc`
- `TaktOS_RV32`: `RISCV/rv32/ioc` (rv32imac, the Debug and Release configurations)

Path variables: `iosonata_loc` (folder that holds `IOsonata`) and
`iocomposer_home`.

Header and library searches use the sibling `IOsonata` checkout first when
available, followed by the IOcomposer installation paths. Both Debug and
Release retain this search order. Keep the selected headers and archive at
the same revision, and clean and rebuild after changing revisions.

The IOsonata library is built as rv32imc, the TaktOS library and this project
as rv32imac. The chip has the A extension, the objects link together.

## How the interrupts are wired

IOsonata owns startup and vectors. Its weak `MSIP_IRQHandler` resolves to
the complete context-switch handler from the TaktOS archive. Other vectors,
including MTIP, remain IOsonata's. TaktOS leaves mtvec, mtvt and mscratch
untouched. Interrupt handlers execute on the interrupted thread stack.

| Item | Value |
| --- | --- |
| software interrupt | MSIP 0x20001800, 1 raises, 0 clears, CPU interrupt 3 |
| scheduler tick | IOsonata Timer DevNo 0, TIMG0, trigger 0 |
| timer IRQ | matrix source 51, CPU interrupt 10 |
| tick priority | TaktOS 1..31 maps to hardware 1..15; default 1 |
| UART0 | matrix source 43, CPU interrupt 2, priority 1 |
| interrupt probe | FROM_CPU_INTR1, source 23, CPU interrupt 8, priority 4 |

The ordinary IOsonata handler keeps MIE clear, so a requested switch waits
for the handler to return. ISR detection uses MPP on this user-mode-capable
core with every task running in machine mode. This detection mode requires
non-nesting handlers. TimerInit owns timer clocks and routing; no CLINT
MTIME initialization is added.

## Validation

The board run supplied on 2026-12-06 completed all 12 configured tests:
12 PASS, 0 FAIL, 0 unsupported, 0 skipped and 0 invalid. The interrupt probe
reported zero sequence errors and zero ISR errors. See the
[raw console output](results/2026-12-06-before-log-drain.txt).

That run measured queue and mutex maximum wake latencies of 83.268 us and
82.300 us. It was collected before the runner drained its BEGIN output
before each test, so queued UART interrupts could overlap measurement.
The aggregate log does not identify the cause of those maximum samples.

The runner now flushes each BEGIN record and waits for the configured log
drain interval with interrupts enabled. At 115200 8N1, the C6's 256-byte
software TX buffer and 128-byte hardware FIFO take about 33.4 ms to empty.
The default 40 ms interval covers this pending output. The wake tests also
report the first latency and the one-based sample number of the maximum.

The [run after log draining](results/after-log-drain.txt) also completed
12 PASS, 0 FAIL, with zero ISR errors. The semaphore, queue and mutex
maximum latencies were 8.643 us, 85.918 us and 96.431 us respectively. Each
maximum was sample 1, equal to `first_latency`. Draining console output did
not remove the queue and mutex spikes. This identifies first-use overhead
in that run, but does not identify its mechanism.

The three wake tests now run two consecutive 64-sample passes using the
same threads and synchronization objects, without logging between passes.
The existing fields retain pass 1; the five `pass2_*` metrics describe pass
2. Rebuild the KVB application and rerun on C6. Compare `first_latency`
with `pass2_first_latency`, and the maximum and sample number for each
pass. Neither pass discards its first sample. This two-pass version still
requires a board run.

The generic RV32 QEMU regression covers archive linking, vector ownership,
ordinary ISR wakeups and timed waits. The board result establishes the
configured C6 integration's functional run; it does not establish a maximum
latency guarantee or interrupt stack headroom. Stack high-water measurements
remain to be collected.

