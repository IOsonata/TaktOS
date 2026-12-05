# TaktOS RISC-V architecture layer

**Status (December 2026):** the `RISCV/rv32/` arch lib is the first deliverable RISC-V port. It builds `libTaktOS_RV32.a` for `rv32imac_zicsr / ilp32` and ships CLINT-compatible weak defaults for `TaktOSTickInit` and `TaktHalTrapDispatch`. The port follows the same file structure as the ARM ports. On-target validation, December 2026: the KVB suite passes 12 of 12 on the ESP32-C6 through the chip-data CLINT variant (`KVB/Targets/ESP32C6`). The weak CLINT defaults and the CLIC variant have not run on silicon, and Thread-Metric has not run on RV32. The legacy `RISCV/esp32c3/` tree is a design sketch only and is not built. Treat ARM as the production target and RV32 as bring-up.

---

## Layout

TaktOS keeps the RISC-V port split the same way as the ARM series:

- `RISCV/include/` holds the generic RISC-V architecture headers used by the
  portable kernel.
- `RISCV/rv32/` is the standard RV32 architecture port used by CLINT-style
  machine-timer / software-interrupt targets.
- `RISCV/esp32c3/` is a separate non-standard Espressif sketch kept for
  reference. ESP32-C3 has no CLINT - its timer / interrupt fabric is
  routed through SYSTIMER + INTMTX. A production ESP32-C3 build overrides
  the weak CLINT defaults with strong defs supplied by the application.

The kernel does not pull in a vendor HAL here. A target port contributes only
what TaktOS itself needs:

- thread frame sizing (`port_rv32.h` - 32-word frame: x1, x3-x31 + mepc + mstatus, 128 B; x0 and sp are not stored)
- deferred context-switch trigger (write 1 to `*g_TaktSoftIntReg`)
- tick source (CLINT mtime / mtimecmp by default; strong override per chip)
- trap dispatch (CLINT MSIP + MTIP by default; strong override per chip)
- first-task launcher

## Shared headers

- `include/TaktKernelCore.h` - `TAKTOS_THREAD_STACK_LAYOUT_OVERHEAD`,
  `TAKT_DEFAULT_SOFT_INT_ADDR` (= `0x02000000u`, standard CLINT MSIP)
- `include/TaktOSCriticalSection.h` - `TaktOSEnterCritical` /
  `TaktOSExitCritical` via `csrr` / `csrci` / `csrw mstatus`, plus
  `TaktOSCtxSwitch` inlined as `*g_TaktSoftIntReg = 1`
- `include/TaktKernelTick.h` - tick entry declaration for the trap path
- `include/takt_riscv_port_api.h` - small target-port API surface
- `include/TaktRiscvClic.h` - chip data for the generic CLIC code
- `include/TaktRiscvClint.h` - chip data for a core-local timer and software
  interrupt at chip-given addresses

## `RISCV/rv32/` - the deliverable port

```
RISCV/rv32/
+-- include/
|   +-- port_rv32.h               # 32-word frame layout, FP gate __riscv_flen
|   +-- TaktKernelCore.h          # thin wrapper around ../include/TaktKernelCore.h
|   +-- TaktKernelTick.h          # thin wrapper
|   +-- TaktOSCriticalSection.h   # thin wrapper
+-- src/
|   +-- ctx_switch.S              # SAFETY BOUNDARY - trap save/restore (rv32imac_zicsr)
|                                 # FP context behind __riscv_flen
|   +-- TaktKernelRiscv.cpp       # stack init + weak CLINT TaktOSTickInit
|                                 # + weak CLINT TaktHalTrapDispatch
+-- ioc/
    +-- Debug                     # libTaktOS_RV32.a (Debug)
    +-- Release                   # libTaktOS_RV32.a (Release)
```

`TaktKernelRiscv.cpp` is the RISC-V counterpart to `ARM/src/TaktKernelCM.cpp` - a single file holding the arch kernel: stack init plus the two weak hooks. Strong overrides of `TaktOSTickInit` and `TaktHalTrapDispatch` can come from application code, a chip-specific source file the user writes, or anywhere else convenient. TaktOS is HAL-agnostic.

## Configuration

Pass the chip's software-interrupt MMIO address through `TaktOSCfg_t.SoftIntAddr`:

```c
// CLINT-based chip (FE310, BL616):
TaktOSCfg_t cfg = { .KernClockHz = 16000000u };          // SoftIntAddr defaults to 0x02000000
TaktOSInit(&cfg);

// GD32VF103 (CLINT at non-standard base):
TaktOSCfg_t cfg = { .KernClockHz = 108000000u, .SoftIntAddr = 0xD1000000u };
TaktOSInit(&cfg);

// ESP32-C3 (no CLINT - INTMTX-routed SYSTEM register):
TaktOSCfg_t cfg = { .KernClockHz = 16000000u, .SoftIntAddr = 0x600C0014u };  // SYSTEM_CPU_INTR_FROM_CPU_0
TaktOSInit(&cfg);
```

Hot-path cost is one load of `g_TaktSoftIntReg` plus one store to MMIO (about 3-4 cycles), fully inlined at every `TaktOSCtxSwitch()` call site - the same shape as ARM's hardcoded SCB ICSR write, with one extra load to fetch the chip-supplied address.

For CLINT-compatible chips the weak `TaktHalTrapDispatch` in `TaktKernelRiscv.cpp` handles two `mcause` values without any user code:

- `0x80000007` (machine timer) - re-arm `mtimecmp += period`, call `TaktKernelTickHandler()`, return 0. The kernel pends a swap via `TaktOSCtxSwitch()` when needed; the resulting MSIP fires as the next trap - mirrors the ARM SysTick to PendSV tail-chain.
- `0x80000003` (machine software interrupt) - clear `*g_TaktSoftIntReg`, return 1.
- anything else - return 0; a strong override extends for external IRQs and exceptions.

`mtime` and `mtimecmp` are derived from the single `SoftIntAddr` value at the standard CLINT layout (MSIP at `base + 0x0000`, mtimecmp at `base + 0x4000`, mtime at `base + 0xBFF8`). No second config field is needed for CLINT chips.

## CLIC chips (generic)

Chips with a Core-Local Interrupt Controller (CLIC) and a separate machine
timer block, such as the Renesas R9A02G021, use the generic CLIC code in
`rv32/src/TaktKernelClic.cpp` instead of the CLINT defaults. The chip supplies
data only, through `TaktRiscvClicConfig()` (see `include/TaktRiscvClic.h`):
CLIC base, mtime and mtimecmp addresses, software-interrupt register with its
trigger and clear values, interrupt IDs, the clicintctl level of the two
interrupts, and an optional timer control register. The software-interrupt
trigger costs one extra load over the CLINT constant store.

Two ways to take the interrupts, selected by `Vectored`:

- `Vectored = 0`: TaktOS owns `mtvec`. Both interrupts are non-vectored and
  enter at `TaktArchTrapEntry`, which is 64-byte aligned because the CLIC
  `mtvec` base is bits 31:6.
- `Vectored = 1`: the chip support owns `mtvec` and the vector table
  (`mtvt`), as the IOsonata R9A02G021 start-up does. TaktOS does not write
  `mtvec`. The two interrupts are hardware vectored and the chip table
  entries for them must jump to `TaktArchTrapEntry`. The IOsonata drivers
  keep working.

The software interrupt must be the lowest level in use: it performs the thread
switch after every other handler has returned. `TaktOSInIsr()` reads
`mintstatus.mil` on a CLIC (non-zero inside a handler), enabled by
`TaktRiscvClicConfig()`.

The KVB suite for the R9A02G021 is in `KVB/Targets/R9A02G021`. It carries the
board glue (`takt_r9a02g021.cpp`): vector entries, CLIC configuration and the
interrupt probe.

Status: compile and link tested only. The R9A02G021 values come from the
hardware manual and are not yet checked on silicon; the KVB run is that check.

## Core-local timer at chip-given addresses (generic)

Some chips have the machine timer and the machine software interrupt of a
CLINT, but not at the standard register layout, or they keep a trap vector
table of their own. The ESP32-C6 is one: MSIP at `0x20001800`, a timer control
register at `+0x04`, mtime at `+0x08`, mtimecmp at `+0x10`, and a vectored
only `mtvec`. The weak CLINT defaults do not fit such a chip.

`rv32/src/TaktKernelClint.cpp` is the generic code for them. The chip supplies
data only, through `TaktRiscvClintConfig()` (see `include/TaktRiscvClint.h`):
mtime and mtimecmp addresses, software-interrupt register with its trigger and
clear values, an optional timer control register, the mtime rate, the two
interrupt numbers, who owns `mtvec`, and how `TaktOSInIsr()` is answered.

- `ChipMtvec = 0`: TaktOS writes `mtvec` (direct mode) with
  `TaktArchTrapEntry`.
- `ChipMtvec = 1`: the chip support owns `mtvec`. Its entries for the two
  interrupts go to `TaktArchTrapEntry`. A table that is out of range of a
  `jal` to the kernel (table in RAM, kernel in flash) uses the second entry
  point `TaktArchTrapEntryT0Saved`: the table entry allocates the frame and
  stores `t0` itself, then jumps through `t0`. See `rv32/src/ctx_switch.S`.
- `IsrTest = TAKT_RISCV_ISR_TEST_MPP`: for a core with user mode that runs
  everything in machine mode. `mstatus.MPP` reads 0 in a thread and 3 in a
  handler, `TaktOSInIsr()` uses it.
- `SoftIntWait = 1`: the software-interrupt register reads back the value
  written. A blocking call then waits on it until the switch is taken.

An application needs no chip-specific call. `TaktOSInit()` calls the weak
hook `TaktHalChipInit()` before it binds the traps. The glue of a chip
defines it and makes its configuration call there. The configuration call
also stores its `SoftIntAddr` as the default of `TaktOSCfg_t.SoftIntAddr`, so
`TaktOSCfg_t cfg = { .KernClockHz = ... }` is enough on such a chip, as it is
on a standard CLINT chip. The glue is linked with the application as object
files, not from a library, so that its hook always replaces the weak one.

The ESP32-C6 target is in `KVB/Targets/ESP32C6`. It carries the board glue
(`takt_esp32c6.cpp`, `takt_esp32c6_vectors.S`): vector table, chip data and
the interrupt probe.

Status: validated on silicon. The KVB suite passes 12 of 12 on an
ESP32-C6-DevKitC-1 at 160 MHz (December 2026), see
`KVB/Targets/ESP32C6/TaktOS_ESP32C6_KvbSuite/README.md`. The generic code
also runs on QEMU `virt` (tick rate, thread switch through the software
interrupt, a far vector table, a driver style handler on the external
interrupt, register integrity under preemption, the MPP test).

## Thread stacks and blocking calls

This port has no interrupt stack. A trap builds its 128-byte frame on the
stack of the interrupted thread, and the trap dispatch, the tick handler and
every chip interrupt handler run below that frame on the same stack. Every
thread stack, the idle thread included, needs room for the frame plus the
deepest handler chain. The idle thread payload is
`TAKTOS_IDLE_THREAD_STACKSIZE` in `include/TaktKernelCore.h`, 256 bytes; build
the library with a larger value for a target with deeper handlers.

The core recognises the software interrupt a few instructions after the store
to the trigger register. `TaktOSCtxSwitchBlock()` in
`include/TaktOSCriticalSection.h` therefore waits until the request has been
taken, so that a blocking call does not read its wake result before the
thread has blocked. The wait reads the trigger register back
(`g_TaktSoftIntWait`, on for a CLINT MSIP, off for the CLIC variant until the
register behaviour of the chip is known).

## FP variants

Three ABI variants are defined; only `rv32_ilp32` is shipped in this drop:

| ABI | `-march` | `-mabi` | Status |
|---|---|---|---|
| rv32_ilp32 | `rv32imac_zicsr` | `ilp32` | Shipped (`libTaktOS_RV32.a`) |
| rv32_ilp32f | `rv32imafc_zicsr` | `ilp32f` | Code present, not built or tested |
| rv32_ilp32d | `rv32imafdc_zicsr` | `ilp32d` | Code present, not built or tested |

When an FP variant is added it becomes another build configuration in the same `RISCV/rv32/ioc/` project, not a separate arch directory. FP context save/restore in `ctx_switch.S` is already gated behind `__riscv_flen`.

## Toolchain

xPack `riscv-none-elf-gcc` 13.2.0 with picolibc for freestanding builds. Same `-std=gnu++23 -fno-exceptions -fno-rtti -Os` flags as the ARM ports.
