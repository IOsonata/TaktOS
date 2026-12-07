# TaktOS RV32 architecture library

`RISCV/rv32/ioc` builds the reusable RV32 archive: context save/restore,
first-thread launch, and a shared scheduler tick using the IOsonata Timer
API. The library supplies no startup or vector table.

The HAL/application owns reset, clocks, mtvec, mtvt, interrupt routing and
ordinary interrupt handlers. IOsonata supplies these for the KVB targets.
The same IOsonata MCU library remains usable with bare-metal applications
and other schedulers.

## Application integration

Use the existing `TaktOSCfg_t` fields. `SoftIntAddr` identifies the register
that requests a deferred context switch. No architecture configuration
pointer or extra timer API is required.

The existing port functions provide the integration points:

- `TaktKernelHandlerAssign`: the RV32 weak default leaves the installed
  vectors untouched and returns false (no MPU guard). An application may
  define it to set the existing software-interrupt trigger/clear values
  and ISR detection mode. `HandlerBaseAddr` does not relocate RV32 vectors.
- `TaktOSTickInit`: defined once in the RV32 library (TaktKernelTick.cpp).
  It configures a high-frequency timer through IOsonata's existing Timer
  API, requests approximately 1000 counter counts per tick and accepts
  rounding within one counter count. The default timer clock is selected
  by the driver. The reference-clock option is not supported.
- `TaktRiscvIrqInit`: supplied by the MCU HAL. It initializes only the
  software-interrupt routing, trigger/clear values, ISR detection and
  translates the requested scheduler tick priority into the HAL timer's
  interrupt priority. It returns a negative value on invalid configuration.
  The generic RV32 library requires this symbol, so an old MCU archive
  cannot silently select a different tick implementation.
- `TaktHalTrapDispatch`: the weak default acknowledges software interrupt
  ID 3 and returns 1 to request the context swap. A custom definition must
  acknowledge the source and increment `g_TaktSwitchSequence` before
  returning 1 for a software switch.

C3, C6 and R9A02 use the same tick code. IOsonata selects the software
interrupt address when the application leaves SoftIntAddr at its default;
their KVB platform files contain only benchmark-specific code.

## Interrupt entries

The application's software-interrupt vector enters `MSIP_IRQHandler`, a
complete context-saving entry in the TaktOS archive, with the interrupted
registers intact. IOsonata provides a weak vector entry that the archive
replaces. All ordinary device interrupts keep their HAL entries.

TaktOS does not export `MTIP_IRQHandler`: IOsonata's MTIMER driver retains
that vector. The QEMU virt regression uses a standalone CLINT adapter in its test
source, and points its timer vector at `TaktArchTrapEntry`. It must not route unrelated exceptions to this entry without supplying
a suitable `TaktHalTrapDispatch`.

The context entry uses the existing `.iram.text.*` linker section so the
ESP32-C6 vector's JAL can reach it. No new linker section is needed. TaktOS
never writes mtvec, mtvt or mscratch.

The software interrupt must run only after ordinary handlers return. On
C6, those handlers keep MIE clear. On R9A02, software interrupt level 1 is
reserved for switching; every kernel-aware ISR must run above level 1.
The saved frame includes mcause, mepc and mstatus for CLIC exception return.
Blocking APIs wait for software-interrupt acknowledgement, independently of
MMIO read-back and trigger polarity.

## ISR detection and stack space

The existing `g_TaktRiscvIsrTest` selects the hardware test:

- `TAKT_RISCV_ISR_TEST_MPP`: a core implementing user mode, all tasks running
  in machine mode, and non-nesting handlers. C6 uses this. A nested `mret`
  clears MPP before the outer handler returns, so this test does not support
  nested handlers or returning nested exceptions.
- `TAKT_RISCV_ISR_TEST_MIL`: CLIC's current interrupt level, including nested
  handlers. R9A02 uses this.
- `TAKT_RISCV_ISR_TEST_NONE`: the default provides no ISR detection. A port
  must select an applicable test before using kernel APIs from interrupts.

Handlers and tick processing use the interrupted thread's stack. Every
thread allocation must include its application's worst-case ISR call depth
and nesting. The RV32 idle stack reserves 512 usable bytes by default;
`TAKTOS_IDLE_THREAD_STACKSIZE` may be increased when building the archive.
The integer context frame is 144 bytes; FP frames are 288/416 bytes.
`TAKTOS_THREAD_MEM_SIZE` includes the fixed frame and alignment overhead.

## Projects and validation

Build `TaktOS_RV32` once per ISA/ABI and build profile. The KVB managed
projects link this archive and their IOsonata MCU archive; only application
integration and tests are compiled in the application project.

`test/qemu_rv32` exercises a board-owned vector table, ordinary C machine
interrupts, preserved mscratch, signals, queue operations and timed waits.
It tests standard CLINT behavior and non-nesting MPP detection. The revised
ESP32-C6 integration passes all 12 configured KVB tests using IOsonata's
startup, vectors and Timer. Both normal Release and the application RAM
diagnostic have board results; see the
[C6 validation record](../KVB/Targets/ESP32C6/TaktOS_ESP32C6_KvbSuite/README.md).
The C6 uses non-nesting handlers. R9A02 timer routing and nested CLIC
operation still require their own hardware validation. FP variants are
not covered by the integer RV32 regression or the C6 board run.

ESP32-C3 uses the same RV32 sources with the `Debug_imc` / `Release_imc`
configurations. Its IOsonata MCU library routes FROM_CPU0 to the generic software-interrupt
entry; the shared RV32 library initializes the timer. See
[C3 integration](README_esp32c3.md). The duplicated C3 kernel port has been
removed; the legacy RAM Thread-Metric application scaffolding remains
unsupported. Wake tracing uses mcycle; leave it disabled on ESP32-C3/C6,
which use a vendor cycle counter.

The shared Timer refactoring passes Release command-line compile/link
checks for C3 (IMC), C6 and R9A02 (IMAC) with xPack RISC-V GCC 15.2.0,
using the managed project source lists and production core HAL objects.
The ELF files contain strong TaktOSTickInit, TaktRiscvIrqInit and
MSIP_IRQHandler symbols. The standalone QEMU IMC build and the C6 wake
IRAM linker regression also pass; QEMU execution was not run. These
checks are not IOcomposer managed builds or hardware results. Fresh
archives and hardware runs remain required.
