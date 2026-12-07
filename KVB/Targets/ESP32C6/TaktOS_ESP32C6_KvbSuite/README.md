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

The [two-pass board run](results/two-pass-flash.txt) completed 12 PASS,
0 FAIL, with zero ISR errors. Each wake test used the same threads and
objects for two consecutive 64-sample passes, with no logging between them.
Neither pass discarded its first sample.

| Wake test | Pass 1 first and maximum, cycles | Pass 2 min / avg / max, cycles |
| --- | ---: | ---: |
| Semaphore | 1999 | 319 / 319 / 319 |
| Queue | 12518 | 486 / 486 / 486 |
| Mutex | 14803 | 363 / 363 / 363 |

All pass-1 maxima occurred on sample 1. Pass 2 was constant in this run.
Its `pass2_max_sample=1` is the first of 64 equal values, not another spike.
The result supports a first-use effect but does not identify its cause.

## Wake-code RAM diagnostic

The measured interval begins immediately before the release operation and
ends after the waiter returns from its blocking call. Object and thread
creation are outside it. The queue direct-handoff path and plain mutex
ownership-transfer path do not have a first-use initialization branch.
The semaphore case likewise performs the same release and resume work on
each iteration. The waiter has already run and blocked before sample 1;
this is not the first launch of a new thread.

The earlier supplied ELF/map places the context entry at `0x40808400`
(RAM), but `TaktHalTrapDispatch` at `0x42003514`,
`TaktOSSemGiveSlowPath` at `0x42004510`,
`TaktQueueHandoffToReceiver` at `0x42004146`, and
`TaktOSMutexUnlockSlowPath` at `0x42003a64` (flash). Benchmark workers and
the KVB kernel adapter are also in flash. These addresses describe that
earlier build, not the two-pass executable. The current linker rules still
place ordinary `.text*`, including `.text.cold`, in flash.

Instruction-fetch stalls are therefore a candidate. Espressif documents
flash-cache timing variation in small benchmarks and using executable RAM
to remove that fetch cost:
[ESP32-C6 speed optimization](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c6/api-guides/performance/speed.html).
This is a hypothesis for the observed first sample, not a measured cause.

`Release_WakeIRAM` is a separate application build for that comparison:

1. Keep the normal `Release` libraries for `TaktOS_RV32` and
   `IOsonata_ESP32C6`; no diagnostic library rebuild is needed.
2. Select `Release_WakeIRAM` for `TaktOS_ESP32C6_KvbSuite` in IOcomposer,
   then clean and build the application.
3. Flash its `ioc/Release_WakeIRAM/TaktOS_ESP32C6_KvbSuite.bin`.
   The CPU description must include `wake IRAM diagnostic`.
4. Capture the complete run and compare both passes against
   `results/two-pass-flash.txt`. Return to `Release` for the normal build.

The application linker fragment `ioc/wake_iram.ld` precedes the existing
IOsonata device script. It places the linked TaktOS code, KVB kernel
adapter, time-test code, RV32 cycle reader and linked compiler helpers in
the existing IRAM region. Their read-only constants move with them. The
existing HAL IRAM code and vector table share the same contiguous image,
with the vector table first. IOsonata still defines the memory regions,
supplies startup and performs the copy through its existing `__iram_*`
symbols. The fragment adds no initialization routine or public API.

GNU ld warns that IRAM/FLASH are declared later because the fragment must
precede the device script. The device script then supplies their actual
addresses and sizes. Region overflow and incorrect placement are link
errors; assertions check the vector position, selected wake functions and
that no existing IRAM input falls outside the startup copy.

Both passes, their handshakes and their sample counts are unchanged. This
is a code-placement experiment, not a change to the kernel algorithm.
If the first-pass spike disappears, that supports flash-fetch cost as its
source. A remaining spike requires further tracing; other interrupt code
still runs from its ordinary locations. Neither outcome establishes a
worst-case latency bound or makes the whole application cache-independent.

The managed XML and linker placement/copy checks pass on the host. The
diagnostic has not yet been built with the target toolchain or run on C6.

## Remaining validation

The generic RV32 QEMU regression covers archive linking, vector ownership,
ordinary ISR wakeups and timed waits. The board result establishes the
configured C6 integration's functional run; it does not establish a maximum
latency guarantee or interrupt stack headroom. Stack high-water measurements
remain to be collected.

