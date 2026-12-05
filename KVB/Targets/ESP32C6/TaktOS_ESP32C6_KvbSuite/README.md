# TaktOS_ESP32C6_KvbSuite

KVB benchmark and validation suite running on TaktOS (RV32 port, core-local
timer at chip-given addresses) for the Espressif ESP32-C6-DevKitC-1. This is
the port validation on the ESP32-C6: the first run on silicon of the tick, the
software-interrupt thread switch and the interrupt legality tests.

## Board

| Item | Value |
| --- | --- |
| MCU | ESP32-C6 (HP core) |
| Core | RV32IMAC, no FPU, machine and user mode |
| Clock | 160 MHz (40 MHz crystal, PLL, IOsonata default) |
| Data RAM | 377 KB at 0x40810000, executable RAM 32 KB at 0x40808000 |
| Console | UART0 TX GPIO16 / RX GPIO17, on-board USB-to-UART bridge, 115200 8N1 |
| LEDs | not used |

## Layout

```
KVB/
|-- ports/platforms/riscv/kvb_platform_riscv.c   cycle count and time (MPCCR, CSR 0x7E2)
|-- ports/kernels/taktos/kvb_port_taktos.c       kvb_taktos_platform_cfg() hook
`-- Targets/
    |-- src/                                      shared main.cpp, UART log
    `-- ESP32C6/
        |-- include/
        |   |-- board.h                           UART pins, console settings
        |   |-- kvb_config_esp32c6.h              stacks, windows, probe, MTIME rate
        |   `-- takt_esp32c6.h                    glue interface, register offsets
        |-- src/
        |   |-- takt_esp32c6_vectors.S            vector table, far entry to the kernel
        |   |-- takt_esp32c6.cpp                  chip data, mtvec
        |   `-- kvb_platform_esp32c6.cpp          names, probe on FROM_CPU_INTR1
        `-- TaktOS_ESP32C6_KvbSuite/ioc/          .project, .cproject
```

Linked-resource variables resolve from the `ioc` folder:
`PARENT-2` is `KVB/Targets/ESP32C6`, `PARENT-3` is `KVB/Targets`,
`PARENT-4` is `KVB`.

## Dependencies

Build these in the same configuration (Debug or Release) first:

- `IOsonata_ESP32C6`: `IOsonata/RISCV/Espressif/ESP32C/ESP32C6/lib/ioc`
- `TaktOS_RV32`: `RISCV/rv32/ioc` (rv32imac, the Debug and Release configurations)

Path variables: `iosonata_loc` (folder that holds `IOsonata`) and
`iocomposer_home`.

The IOsonata library is built as rv32imc, the TaktOS library and this project
as rv32imac. The chip has the A extension, the objects link together.

## How the interrupts are wired

`mtvec` of the ESP32-C6 is vectored only. CPU interrupt n enters at
table + 4 * n, exceptions at the table base, and `mcause` holds n. The
IOsonata start-up installs a table whose 32 entries all go to
`RISCV_TrapHandler`. That handler saves the caller saved registers, which is
right for a driver interrupt and not enough to switch threads.

The glue is also used outside KVB: an application links
`takt_esp32c6.cpp` and `takt_esp32c6_vectors.S` and makes no chip-specific
call, `TaktOSInit()` runs the glue through `TaktHalChipInit()`. The IOsonata
example `RISCV/Espressif/ESP32C/ESP32C6/exemples/UartPrbsTxTestTaktOS` does
that.

`TaktEsp32c6Init()` installs a second table, `TaktEsp32c6VectorTable`, the
same except for entries 3 and 7, and fills `TaktRiscvClintCfg_t` with
`ChipMtvec = 1`. Every other interrupt and every exception still reaches the
IOsonata handler.

The table is in executable RAM at 0x408084xx, the kernel in flash at
0x42000000, out of range of a `jal`. Entries 3 and 7 go to a four instruction
stub next to the table that allocates the frame, stores `t0` and jumps through
`t0` to `TaktArchTrapEntryT0Saved`.

| Item | Value |
| --- | --- |
| software interrupt | MSIP 0x20001800, 1 raises, 0 clears, CPU interrupt 3 |
| timer control | MTIMECTL 0x20001804 = 3 (counter enable, interrupt enable) |
| mtime, mtimecmp | 0x20001808, 0x20001810 |
| tick | CPU interrupt 7 |
| thread switch | CPU interrupt 3 |
| mtime rate | CPU clock (assumed, see below) |
| UART0 | interrupt matrix source 43, CPU interrupt 2, priority 1 (IOsonata) |
| interrupt probe | FROM_CPU_INTR1, source 23, register 0x600C5094, CPU interrupt 8, priority 4 |

The two core-local interrupts have a fixed priority below every interrupt
routed through the matrix, and the IOsonata handler does not re-enable
interrupts. A thread switch requested from a driver handler is therefore taken
after that handler has returned.

`TaktOSInIsr()` uses `mstatus.MPP`: the core has user mode, so MPP reads 0 in
a thread (set by the last `mret`) and 3 in a handler.

## What a pass shows

- tick: the SCHED and TIME groups run with correct timing, which needs the
  machine timer interrupt at the right rate (MTIME clock, MTIMECMP re-arm).
- thread switch: every SCHED, SYNC and IPC test needs the software interrupt
  and the far entry into the kernel.
- interrupt legality: the IRQ group calls kernel ISR APIs from the probe
  handler and expects blocking calls to be refused there. That uses
  `TaktOSInIsr()` through `mstatus.MPP`.
- coexistence: the log goes out through the IOsonata UART interrupt while the
  kernel runs, through the other entries of the same vector table.

## Result on silicon

ESP32-C6-DevKitC-1, 160 MHz, Debug configuration, December 2026: 12 of 12
tests pass (SCHED, SYNC, IPC, TIME and RT groups, the interrupt probe
included).

What the run established:

- MTIME counts at the CPU clock. `TIME_SLEEP_001` shows no error against the
  cycle counter over 80 samples. `KVB_ESP32C6_MTIME_HZ` stays 0.
- MTIMECMP is a full 64-bit register. The run lasts well past 2^32 counts
  (27 s at 160 MHz).
- `mstatus.MPP` reads 0 in a thread and 3 in a handler, so `TaktOSInIsr()`
  is right on this core.
- The vector table and the far entry into the kernel work, for the tick, for
  a switch requested by a thread and for a switch requested from a driver
  interrupt.
- `mideleg` reads 0x111 after the boot ROM: CPU interrupts 0, 4 and 8 are
  delegated to user mode. A delegated interrupt is never pending in machine
  mode. The probe (CPU interrupt 8) clears its bit, and `TaktEsp32c6Init()`
  clears bits 3 and 7. A driver on a delegated CPU interrupt needs the same.

Figures of that run, in CPU cycles: semaphore wake 303 min, 319 avg; queue
wake 473 min, 721 avg; mutex wake 342 min, 662 avg; trigger to interrupt 242
avg; interrupt to thread 384 avg.

## Open points

- Worst-case latencies have outliers that the Cortex-M targets do not show:
  queue wake 15828 and mutex wake 20862 cycles maximum, and one 1-tick sleep
  that woke 55200 cycles before its target. The cause is not established.
  The kernel runs from flash through the cache, a cache miss on first
  execution is the first thing to check (Release build, or the kernel in
  executable RAM).
- MSIP read-back. The blocking calls wait until MSIP reads 0 again. The run
  passes, which does not tell whether the wait is taken. If MSIP does not
  read back the value written, the wait ends at once and nothing breaks.
- Flash cache. Code that suspends the flash cache must keep interrupts masked
  for that time, as the tick and the switch enter flash code.
- `TAKTOS_WAKE_TRACE_ENABLE` reads the `mcycle` CSR, which this core does not
  have. Leave it off on this target.
