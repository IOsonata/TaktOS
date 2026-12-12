# TaktOS_ESP32C6_KvbSuite

KVB benchmark and validation suite running on TaktOS (RV32 INTMTX port,
SYSTIMER for the scheduler tick) for the Espressif ESP32-C6-DevKitC-1. The suite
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

The project links the reusable TaktOS_RV32_INTMTX archive and the IOsonata MCU
archive. TaktOS implements SYSTIMER with INTMTX directly; the HAL supplies
only target data and startup clocks/vectors. The application platform
source contains benchmark identification and the interrupt probe.
Clean-build both archives. The Release hardware runs below cover the
INTMTX port before and after the RV32 switch and queue changes.

## Dependencies

Build these first, selecting Debug/Release for IOsonata and
Debug_imac/Release_imac for TaktOS:

- `IOsonata_ESP32C6`: `IOsonata/RISCV/Espressif/ESP32C/ESP32C6/lib/ioc`
- `TaktOS_RV32_INTMTX`: `RISCV/rv32/intmtx/ioc` (rv32imac, Debug_imac and Release_imac)

Path variables: `iosonata_loc` (folder that holds `IOsonata`) and
`iocomposer_home`.

Debug, Release and Release_WakeIRAM search the sibling `IOsonata` checkout
first for headers, the archive and both linker scripts, then use the
IOcomposer installation paths. Build the matching IOsonata archive there
before building KVB. Refresh and clean the managed project after changing
checkouts. The link command should use `-T "gcc_esp32c6.ld"` with no
absolute path. That script supplies `Esp32RomClockUpdate` and includes
`gcc_riscv_flash.ld`. For direct boot the map must show `.reset` at
`0x42000008`, immediately after the eight-byte flash header.

The IOsonata library is built as rv32imc, the TaktOS library and this project
as rv32imac. The chip has the A extension, the objects link together.

## How the interrupts are wired

IOsonata owns startup and vectors. Its weak `MSIP_IRQHandler` resolves to
the complete context-switch handler from the TaktOS archive; slot 9
resolves to its system timer entry. Other vectors, including MTIP, remain IOsonata's. TaktOS leaves mtvec, mtvt and mscratch
untouched. Interrupt handlers execute on the interrupted thread stack.

| Item | Value |
| --- | --- |
| software interrupt | MSIP 0x20001800, 1 raises, 0 clears, CPU interrupt 3 |
| scheduler tick | SYSTIMER COMP0, 16 MHz |
| timer IRQ | matrix source 57, CPU interrupt 9 |
| tick priority | TaktOS 1..31 maps to hardware 1..15; default 2 |
| UART0 | matrix source 43, CPU interrupt 2, priority 1 |
| interrupt probe | FROM_CPU_INTR1, source 23, CPU interrupt 8, priority 4 |

The ordinary IOsonata handler keeps MIE clear, so a requested switch waits
for the handler to return. ISR detection uses MPP on this user-mode-capable
core with every task running in machine mode. This detection mode requires
non-nesting handlers. IOsonata supplies the clock and target data; TaktOS
owns system timer and routing. Both TIMG channels remain free.

## Validation

### INTMTX/SYSTIMER Release after the RV32 switch and queue changes, 2026-12-12

The [new KVB log](results/2026-12-12-release-intmtx-optimized.txt) and the
[2026-12-07 baseline](results/2026-12-07-release-intmtx.txt) report
the same settings: ESP32-C6-DevKitC-1 at 160 MHz, 1 kHz tick, GCC 15.2.0,
size optimization and 16-byte queue messages. Both are normal Release
runs, not the WakeIRAM diagnostic. Both passed all 12 tests, all 80 sleep
samples matched the requested tick counts, and all 64 interrupt probes
completed without trigger or ISR errors.

| KVB measurement | Before | After |
|---|---:|---:|
| Cooperative yields/s | 679,829 | 764,648 |
| Queue send/receive pairs/s | 239,048 | 397,219 |
| Semaphore wake, pass 2 (cycles) | 321 | 295 |
| Queue wake, pass 2 (cycles) | 488 | 337 |
| Mutex wake, pass 2 (cycles) | 365 | 339 |
| Trigger to KVB callback, average (cycles) | 176 | 176 |
| KVB callback to thread, average (cycles) | 391 | 365 |
| Trigger to thread, average (cycles) | 567 | 541 |
| KVB callback to thread, maximum (cycles) | 994 | 969 |
| Trigger to thread, maximum (cycles) | 2,828 | 2,803 |

The 10-second yield rate rose 12.5%. The same-thread queue test, which
checks the payload, completed 66.2% more pairs per second. Uncontended
semaphore and mutex throughput changed by less than 0.04%.

Each second-pass wake time was identical across its 64 samples. The
semaphore and mutex saved 26 cycles each. The queue saved 151 cycles.
The interrupt callback posts a semaphore; its average time to the waiting
thread fell by the same 26 cycles, from 2.44 to 2.28 us.

The largest first-pass wake times were on sample 1: 772 cycles for the
semaphore, 12,234 for the queue (76.46 us) and 13,144 for the mutex
(82.15 us). The separate jitter test measured 28 early intervals and no
late intervals. The largest deviation was 241 us on a one-tick sleep.

### INTMTX/SYSTIMER Release hardware result — 2026-12-07

[Complete board log](results/2026-12-07-release-intmtx.txt).
Maintainer-reported Release run after the architecture refactoring
(exact commit not recorded in the console log). ESP32-C6-DevKitC-1,
RV32IMAC at 160 MHz, 1 kHz tick, GCC 15.2.0, size optimization,
soft-float. **12 PASS, 0 FAIL, 0 unsupported, 0 skipped, 0 invalid.**
The maintainer also confirmed successful operation of IOsonata
UartPrbsTxTestTaktOS with the refactored architecture.

| Throughput (10-second measurements) | Operations/s |
| --- | ---: |
| Cooperative yield | 679,829 |
| Semaphore give/take pairs | 1,393,982 |
| Mutex lock/unlock pairs | 1,261,853 |
| Priority-protect mutex pairs | 620,221 |
| Queue send/receive pairs | 239,048 |

All three scheduling workers executed 2,266,095 yields each.
Non-owner mutex unlock was rejected; all 80 sleep-accuracy samples
reported zero tick error.

| Wake latency | Pass 1 min / avg / max (cycles) | Pass 2 min / avg / max (cycles) |
| --- | ---: | ---: |
| Semaphore | 321 / 328 / 798 | 321 / 321 / 321 |
| Queue | 488 / 693 / 13,664 | 488 / 488 / 488 |
| Mutex | 365 / 571 / 13,169 | 365 / 365 / 365 |

All first-pass maxima occurred at sample 1. All 64 samples in each
second pass reported identical values (2.01, 3.05 and 2.28 us).
The interrupt probe had zero errors and zero ISR errors over 64 samples.

| IRQ interval | Average (cycles) | Maximum (cycles) |
| --- | ---: | ---: |
| Trigger to KVB callback | 176 | 1,834 |
| KVB callback to thread | 391 | 994 |
| Trigger to thread | 567 | 2,828 |

The total mean was 3.54 us, maximum 17.68 us, at sample 1.
Cycle-based sleep jitter reported 28 early and zero late samples,
with an absolute maximum of 242 us. The first-use peaks and fractional
tick jitter are performance observations, not functional failures.

### Historical TIMG0 results

The following measurements were made with the preceding implementation
using TIMG0. They are retained as historical evidence, distinct from the
new INTMTX/SYSTIMER run.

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

1. Keep `Release_imac` for `TaktOS_RV32_INTMTX` and `Release` for
   `IOsonata_ESP32C6`; no diagnostic library rebuild is needed.
2. Select `Release_WakeIRAM` for `TaktOS_ESP32C6_KvbSuite` in IOcomposer,
   then clean and build the application. Python 3 must be on the build
   PATH. The post-build step must report `Wake IRAM check: PASS` before
   flashing, including `IRQ probe in RAM` for the current diagnostic;
   it creates the `.bin` only after validating the final ELF.
3. Flash its `ioc/Release_WakeIRAM/TaktOS_ESP32C6_KvbSuite.bin`.
   The CPU description must include `wake IRAM diagnostic`.
4. Capture the complete run and compare both passes against
   `results/two-pass-flash.txt`. Return to `Release` for the normal build.

The application uses three linker scripts in this order:

1. `ioc/wake_iram.ld`
2. The existing IOsonata `gcc_esp32c6.ld`
3. `ioc/wake_iram_symbols.ld`

The placement fragment puts the linked TaktOS code, KVB kernel
adapter, time-test code, RV32 cycle reader and linked compiler helpers in
the existing IRAM region. Their read-only constants move with them. It also
selects the C6 probe trigger and handler function sections, leaving the
rest of that platform object under the ordinary HAL linker rules. The
existing HAL IRAM code and vector table share the same contiguous image,
with the vector table first. IOsonata still defines the memory regions,
supplies startup and performs the copy through its existing `__iram_*`
symbols. The final fragment defines those copy symbols after the HAL's
defaults. Neither fragment adds an initialization routine or public API.

The first diagnostic ELF exposed a zero-byte startup copy: its RAM image
occupied `0x40808000..0x4080dd24`, but both `__iram_start__` and
`__iram_end__` resolved to `0x4080de00`. The original single fragment
defined the symbols before the HAL script. A reference-bearing object
before the scripts reproduced this failure with the RV32 linker: the HAL
defaults won, despite a successful link. Defining the copy symbols last
corrects that case.

GNU ld warns that IRAM/FLASH are declared later because the fragment must
precede the device script. The device script then supplies their actual
addresses and sizes. Region overflow and incorrect placement are link
errors; assertions check the vector position, selected wake functions and
that no existing IRAM input falls outside the startup copy. The post-build
`ioc/check_wake_iram.py` independently checks the finished ELF's copy
symbols against the section and load segment, plus the reset entry,
direct-boot header, vector and wake-code placement. It then runs objcopy
and verifies the resulting binary contains the RAM payload. A failed check
removes the diagnostic `.bin`, including an old image from a prior build.
The checker uses only Python's standard library.

Both passes, their handshakes and their sample counts are unchanged. This
is a code-placement experiment, not a change to the kernel algorithm.
Other interrupt code still runs from its ordinary locations. The diagnostic
does not make the whole application cache-independent.

The regression uses the real IOsonata linker scripts and RV32 assembly
fixtures, including a startup object before the script arguments:

```sh
python3 tests/test_wake_iram_link.py --iosonata-root /path/to/IOsonata
```

It requires RISC-V binutils on PATH; use `--toolchain-prefix` to select
another installation. With GNU RISC-V ld 2.44, the original order links
successfully but fails the ELF check; the corrected order passes copy
symbol, binary payload and managed-project checks. The supplied failing
diagnostic ELF is also rejected by the checker. These are link checks,
not a firmware execution test.

### Board result after the startup-copy correction

The [RAM diagnostic run](results/two-pass-wake-iram.txt) boots with the
`wake IRAM diagnostic` banner and completes 12 PASS, 0 FAIL, with zero
interrupt sequence errors and zero ISR API errors. This verifies the
corrected diagnostic on the C6 board. The console capture contains no
build output, so it does not record the post-build check message.

| Wake test | Flash pass 1 first/max, cycles | Flash pass 2, cycles | RAM both passes min/avg/max, cycles |
| --- | ---: | ---: | ---: |
| Semaphore | 1999 | 319 | 321 / 321 / 321 |
| Queue | 12518 | 486 | 488 / 488 / 488 |
| Mutex | 14803 | 363 | 362 / 362 / 362 |

All 128 samples of each RAM wake test have the same measured latency,
including the first sample of each pass. At 160 MHz these are 2.00625 us,
3.05 us and 2.2625 us. Warm flash performance differs by only one or two
cycles. Removing flash accesses from the selected code and constants
removes the first-use spikes in this run. This supports flash/cache access
as their source; it does not identify a particular cache event or establish
a worst-case bound.

### Remaining interrupt-probe variation

The same run reports a maximum trigger-to-callback time of 1973 cycles
(12.331 us), callback-to-thread time of 604 cycles (3.775 us), and total
trigger-to-thread time of 2577 cycles (16.106 us). Their averages are 181,
385 and 566 cycles respectively. The existing log does not identify which
sample produced each maximum.

The timestamps bracket the platform trigger call, the KVB callback and
the waiter's return. The `irq` timestamp follows IOsonata dispatch and the
C6 probe handler; it is not the hardware vector-entry timestamp.
IOsonata's `RISCV_TrapHandler` already resides in executable RAM. The
application's `kvb_platform_irq_probe_trigger` and
`kvb_esp32c6_probe_isr` remained in flash in this run because their sections
in `kvb_platform_esp32c6.o` were not selected by the diagnostic fragment.

The [run with IRQ sample numbers](results/wake-iram-irq-samples.txt) also
completes 12 PASS, 0 FAIL, with zero sequence and ISR errors. Both passes
of the semaphore, queue and mutex wake tests remain constant at 322, 489
and 364 cycles respectively. Probe code placement is unchanged in this
run; the added fields locate each IRQ maximum within its 64-sample pass:

| Interval | Average, cycles | Maximum, cycles | Maximum sample |
| --- | ---: | ---: | ---: |
| Trigger to KVB callback | 164 | 850 | 1 |
| KVB callback to waiter | 383 | 437 | 1 |
| Trigger to waiter | 548 | 1287 | 1 |

The reported maxima are all on sample 1. They exceed the averages, so
this is a first-interrupt peak, unlike the constant thread wake tests.
The indices retain the first occurrence of a tie; the aggregate log does
not exclude other samples with equal or smaller peaks. It supports a
first-use explanation without proving which instruction or access caused it.

### Probe code in RAM

The current `Release_WakeIRAM` diagnostic additionally places only
`kvb_platform_irq_probe_trigger` and `kvb_esp32c6_probe_isr` in the existing
RAM copy. Their exact input sections were verified in the supplied map.
The static C++ handler is selected by its mangled section name; the final
ELF check requires its local function symbol to exist uniquely in RAM.
The check also verifies the trigger and IOsonata trap-handler addresses.
It fails if a compiler or naming change leaves either probe function out.

The RISC-V link regression passes with both probe functions selected and
rejects each selector removed separately. It also checks that platform
probe initialization remains in flash; the architecture tick is in RAM. IRQ metrics, sample
counts and timestamp locations are unchanged. No HAL or kernel-library
rebuild is required.

The [board run after placing the probe in RAM](results/wake-iram-irq-ram.txt)
completes 12 PASS, 0 FAIL, with zero sequence and ISR errors. The large
first-interrupt peak is absent in this run:

| Interval | Probe in flash: maximum, cycles | Probe in RAM: average, cycles | Probe in RAM: maximum, cycles |
| --- | ---: | ---: | ---: |
| Trigger to KVB callback | 850 | 149 | 151 |
| KVB callback to waiter | 437 | 382 | 382 |
| Trigger to waiter | 1287 | 531 | 533 |

The RAM maxima correspond to 0.94375 us, 2.3875 us and 3.33125 us at
160 MHz. Callback-to-waiter time is constant across all 64 samples. The
other maxima are only two cycles above their reported averages. All
`max_*_sample` values remain 1; for the constant callback interval this
records the first of equal values, not an initial spike. The comparison
supports flash fetches in the two probe functions as the source of the
large first-interrupt peak. The capture contains console output only;
it does not include the build-time placement-check message or ELF.

Semaphore and queue wake times remain constant across both passes at
321 cycles (2.00625 us) and 473 cycles (2.95625 us). Mutex pass 1 is
constant at 362 cycles (2.2625 us). Mutex pass 2 reports min/avg/max of
362/368/798 cycles, with its maximum at sample 18 and its first sample at
362 cycles. This later maximum of 4.9875 us is separate from the first-use
peaks. The aggregate log does not identify its cause or the number of
elevated samples; attributing it to the scheduler tick would require an
interrupt trace. No further kernel or HAL change is justified by that
sample alone.

## Remaining validation

The generic RV32 QEMU regression covers archive linking, vector ownership,
ordinary ISR wakeups and timed waits. The board result establishes the
configured C6 integration's functional run; it does not establish a maximum
latency guarantee or interrupt stack headroom. Stack high-water measurements
remain to be collected.
