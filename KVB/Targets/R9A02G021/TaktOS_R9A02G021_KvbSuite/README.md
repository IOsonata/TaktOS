# TaktOS_R9A02G021_KvbSuite

KVB benchmark and validation suite running on TaktOS (RV32 port, CLIC variant)
for the Renesas FPB-R9A02G021. This is the port validation of the RISC-V CLIC
variant: the first run on silicon of the tick, the software-interrupt thread
switch and the interrupt legality tests.

## Board

| Item | Value |
| --- | --- |
| MCU | R9A02G021 |
| Core | RV32IMAC Zba Zbb Zbs, CLIC |
| Clock | 48 MHz (HOCO, IOsonata default) |
| Data RAM | 12 KB at 0x20004000 |
| Console | SAU UART0 TxD0_B P302 / RxD0_B P303, J-Link OB VCOM, 115200 8N1 |
| LEDs | not used |

## Layout

```
KVB/
|-- ports/platforms/riscv/kvb_platform_riscv.c   mcycle time, CLIC interrupt probe
|-- ports/kernels/taktos/kvb_port_taktos.c       kvb_taktos_platform_cfg() hook
`-- Targets/
    |-- src/                                      shared main.cpp, UART log
    `-- R9A02G021/
        |-- include/
        |   |-- board.h                           UART pins, console settings
        |   |-- kvb_config_r9a02g021.h            stacks, windows, probe level
        |   `-- takt_r9a02g021.h                  CLIC glue interface
        |-- src/
        |   |-- takt_r9a02g021.cpp                MSIP/MTIP vector entries, CLIC setup
        |   `-- kvb_platform_r9a02g021.cpp        names, probe on CLIC ID 50
        `-- TaktOS_R9A02G021_KvbSuite/ioc/        .project, .cproject
```

Linked-resource variables resolve from the `ioc` folder:
`PARENT-2` is `KVB/Targets/R9A02G021`, `PARENT-3` is `KVB/Targets`,
`PARENT-4` is `KVB`.

## Dependencies

Build these in the same configuration (Debug or Release) first:

- `IOsonata_R9A02G021`: `IOsonata/RISCV/Renesas/R9A02/R9A02G021/lib/ioc`
- `TaktOS_RV32`: `RISCV/rv32/ioc` (rv32imac, the Debug and Release configurations)

Path variables: `iosonata_loc` (folder that holds `IOsonata`) and
`iocomposer_home`.

## How the interrupts are wired

The IOsonata start-up owns `mtvec` (CLIC mode) and the hardware vectored table
at `mtvt`. `takt_r9a02g021.cpp` replaces the weak table entries of CLIC ID 3
(machine software interrupt) and ID 7 (machine timer) with a jump to
`TaktArchTrapEntry`, and fills `TaktRiscvClicCfg_t` with `Vectored = 1`:

| Item | Value |
| --- | --- |
| CLIC | 0xE2000000, interrupt control at +0x1000 |
| mtime, mtimecmp | 0xE6000000, 0xE6000008 |
| software interrupt | MSIP 0xE6000FFC, 0 raises, 1 clears |
| timer clock | MACTCR (0x4001A000) = 3, CPU clock |
| tick | ID 7, level 8 |
| thread switch | ID 3, level 1, lowest in use |
| UART | level 6 |
| interrupt probe | ID 50 (IELSR31), level 4, made pending through clicintip |

## What a pass shows

- tick: the SCHED and TIME groups run with correct timing, which needs the
  machine timer interrupt at the right rate (mtime clock source, mtimecmp
  re-arm).
- thread switch: every SCHED, SYNC and IPC test needs the software interrupt.
- interrupt legality: the IRQ group calls kernel ISR APIs from the probe
  handler and expects blocking calls to be refused there. That uses
  `TaktOSInIsr()` through `mintstatus.mil`.
- coexistence: the log goes out through the IOsonata UART interrupt while the
  kernel runs.

## Not verified yet

- The values in the table come from the R9A02G021 manual and the CLIC
  specification. None has run on silicon.
- Whether `clicintip` can be written from software on this CLIC. The probe
  depends on it. If the IRQ group reports the probe as unsupported, that is
  the reason.
- Memory: the linked image uses about 8.2 KB of the 12 KB data RAM for
  `.data` and `.bss`; the rest is the start-up stack and heap.
