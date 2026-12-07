# TaktOS RV32 architecture library

`RISCV/rv32/ioc` builds the reusable RV32 archive: context save/restore,
first-thread launch, and weak standard CLINT tick handling. The library has
no HAL dependency and supplies no startup or vector table.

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
- `TaktOSTickInit`: the weak default uses the standard hart-0 CLINT layout,
  with `KernClockHz` equal to the MTIME frequency. Other timer layouts use
  a HAL/application definition that initializes one scheduler tick source.
- `TaktHalTrapDispatch`: the weak default acknowledges software interrupt
  ID 3 and returns 1 to request the context swap. If the default CLINT tick
  was initialized, ID 7 advances its compare and calls the kernel tick.
  A custom definition must acknowledge the source and increment
  `g_TaktSwitchSequence` before returning 1 for a software switch.

The C6 and R9A02 KVB applications define the first two functions in their
platform source. Their `TaktOSTickInit` uses IOsonata's existing `TimerInit`
and continuous trigger callback to call `TaktKernelTickHandler`. Timer
selection, clock acquisition and peripheral interrupt dispatch stay with
IOsonata. The applications request about 1000 timer counts per kernel tick
and accept rounding within one counter tick. Initialization stops if the
timer cannot provide the requested period.

## Interrupt entries

The application's software-interrupt vector enters `MSIP_IRQHandler`, a
complete context-saving entry in the TaktOS archive, with the interrupted
registers intact. IOsonata provides a weak vector entry that the archive
replaces. All ordinary device interrupts keep their HAL entries.

TaktOS does not export `MTIP_IRQHandler`: IOsonata's MTIMER driver retains
that vector. A standard CLINT application using the weak tick implementation
can point its timer vector directly at `TaktArchTrapEntry`, as the QEMU test
does. It must not route unrelated exceptions to this entry without supplying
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
configurations. Its IOsonata MCU library implements the existing tick hook
and routes FROM_CPU0 to the generic software-interrupt entry. See
[C3 integration](README_esp32c3.md). The duplicated C3 kernel port has been
removed; the legacy RAM Thread-Metric application scaffolding remains
unsupported. Wake tracing uses mcycle; leave it disabled on ESP32-C3/C6,
which use a vendor cycle counter.
