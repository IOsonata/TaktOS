# TaktOS RV32 architecture libraries

Like Cortex-M, the RV32 ports own scheduler initialization, context
save/restore, ISR detection, interrupt priorities and the tick timer.
They include no HAL headers, link no HAL library and call no HAL functions.
The target supplies the mandatory data symbols in
[`port_rv32_target.h`](rv32/include/port_rv32_target.h). There is no weak
hardware fallback. Missing required target data is a link error.

## Managed projects

| Library | IOcomposer project | Timer | Current target |
| --- | --- | --- | --- |
| TaktOS_RV32_CLINT | `rv32/clint/ioc` | MTIME / MTIMECMP | QEMU virt |
| TaktOS_RV32_CLIC | `rv32/clic/ioc` | MTIME / MTIMECMP | R9A02G021 |
| TaktOS_RV32_INTMTX | `rv32/intmtx/ioc` | SYSTIMER UNIT0 / COMP0 | ESP32-C3, ESP32-C6 |

Each project builds the same RV32 kernel and context switch sources,
selecting its architecture's TaktKernelTick.cpp. Use the explicit ISA
suffix in every build configuration:

| Debug | Release | ISA | ABI |
| --- | --- | --- | --- |
| Debug_imc | Release_imc | rv32imc_zicsr | ilp32 |
| Debug_imac | Release_imac | rv32imac_zicsr | ilp32 |
| Debug_imafc | Release_imafc | rv32imafc_zicsr | ilp32f |
| Debug_imafdc | Release_imafdc | rv32imafdc_zicsr | ilp32d |

The application and kernel archive must agree on floating-point ABI and
context frame size. C3 uses IMC; C6 and R9A02 use IMAC. None requires F
or D. Select hardware-FP builds only for a target with that extension,
and enable the FPU during target startup before executing FP code.
Build once per architecture, ISA/ABI and build configuration, not per MCU.

## Target interface

The HAL owns startup, clocks, peripheral pin/interrupt allocations and the
vector table. Its MCU source provides data with ordinary C linkage and
fixed-width scalar types; it need not include a TaktOS header or reference
a kernel symbol. Architectures provide the actual register accesses.
The application links both archives.

Shared target data:
- Software interrupt register address and set/clear values.
- Actual timer input frequency in Hz (initialized by the target).

CLINT and CLIC additionally require MTIME and MTIMECMP addresses, plus
an optional control register address/value to enable the target clock.
Supply zero for both control fields if MTIMER is already running.
CLIC requires the CLIC base; the port reads the configured number of
level bits and sets the interrupt attributes and levels itself.
INTMTX requires the matrix/control/SYSTIMER bases, target source IDs,
disabled input value and optional delegation mask. Register layouts are
implemented in TaktOS, not the HAL.

RV32 requires no application-supplied clock value; a zero-initialized
TaktOSCfg_t is sufficient. SoftIntAddr is
optional and, if specified, must match the target data. The RV32 clock
source defaults to the target-provided timer clock. Explicit reference
clock selection is not supported by these ports.

## Interrupt ownership

Machine software IRQ 3 enters the common TaktOS context entry directly.
CLINT and CLIC reserve MTIP 7 for the scheduler timer. INTMTX reserves
CPU input 9 for SYSTIMER_TARGET0; C3 also routes FROM_CPU0 to input 3;
C6 uses its native MSIP source. The HAL vector table supplies the normal
bare-metal default handlers; the selected architecture archive provides
strong handlers, just as a Cortex-M SysTick/PendSV port does.

Ordinary peripheral interrupts remain HAL-owned. INTMTX and CLINT
implementations use MPP-based ISR detection: U-mode-capable cores, all
tasks in M-mode, and non-nesting ordinary handlers. An M-only core or
nested basic interrupts require a different ISR detection implementation.
CLIC uses the current interrupt level (MIL) and keeps the deferred
software context switch at level 1. Kernel-aware peripheral ISRs must
run above that level. The architecture timer priority maps to levels 2
through the maximum level. Standard CLINT priority is fixed.

TaktOS saves context on the interrupted thread's stack. Include the
worst-case interrupt call depth and nesting in thread stack sizing.
The integer RV32 frame is 144 bytes; FP frames are 288/416 bytes.
The default RV32 idle stack reserves 512 usable bytes.

INTMTX SYSTIMER does not consume TIMG channels. R9A02 MTIMER uses ICLK,
leaving TAU channels free. Do not change the R9A02 CPU clock while the
scheduler is running without reconfiguring the tick, as with CPU-clock
SysTick. An ordinary HAL Timer handle cannot take an active ICLK MTIMER.

## Validation

The prior C6 KVB hardware results were obtained using the previous
implementation; they do not validate this architecture refactoring.
C3, C6 and R9A02 Debug and Release command-line compile/link checks use their
managed project source lists, production core MCU objects and xPack
RISC-V GCC 15.2.0. Standalone HAL links without TaktOS pass for all three MCUs. The CLINT
QEMU regression passes 6,077 checks with zero failures in both normal
and inline RV32IMC builds; omitting the target-data provider fails at link
time as intended. C6 wake-IRAM link regression passes. Hardware results
remain pending.

All 24 managed architecture configurations compile in a command-line
cross-build using their ISA/ABI options (three architectures, four ISA
variants, two build profiles). Hardware-FP variants pass the CLINT QEMU
regression (6,146 checks each for F and D), including all FP registers and
fcsr across preemption. There is no F/D MCU hardware validation yet.
