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
| TaktOS_RV32_CLINT | `rv32/clint/ioc` | MTIME / MTIMECMP | QEMU virt; RP2350 Hazard3 core 0 (Pico 2 USB KVB 12/12) |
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
context frame size. C3 uses IMC; C6, R9A02 and RP2350 use IMAC. None requires F
or D. Select hardware-FP builds only for a target with that extension,
and enable the FPU during target startup before executing FP code.
Build once per architecture, ISA/ABI and build configuration, not per MCU.

## Build and link an application

Keep the TaktOS and IOsonata repositories beside one another. Import the
MCU library, matching TaktOS architecture library, and example's ioc folder
in IOcomposer. Use matching build profiles, with the explicit ISA suffix
on TaktOS only:

| MCU | IOsonata Release | TaktOS Release | KVB / UART example |
| --- | --- | --- | --- |
| ESP32-C3 | IOsonata_ESP32C3: Release | TaktOS_RV32_INTMTX: Release_imc | Release |
| ESP32-C6 | IOsonata_ESP32C6: Release | TaktOS_RV32_INTMTX: Release_imac | Release |
| R9A02G021 | IOsonata_R9A02G021: Release | TaktOS_RV32_CLIC: Release_imac | Release |
| RP235xA Hazard3 (Pico 2) | IOsonata_RP235xA_RISCV: Release | TaktOS_RV32_CLINT: Release_imac | Release |
| RP235xB Hazard3 | IOsonata_RP235xB_RISCV: Release | TaktOS_RV32_CLINT: Release_imac | Release |

For Debug use the corresponding Debug, Debug_imc or Debug_imac
configurations. Build the MCU library and TaktOS library before the
application; do not link a Debug archive into a Release application.
The C6 Release_WakeIRAM diagnostic links the regular Release_imac
TaktOS archive. Remove the obsolete TaktOS_RV32 project from the IDE
workspace without deleting repository files. Import the new architecture
project instead.

IOsonata installer library builders v2.4.3 discover
`RISCV/rv32/<architecture>/ioc` on macOS, Linux and Windows. They build
all eight named configurations and verify the expected archives. Manual
IOcomposer builds remain available as described above.

Check the managed project configuration and consumer references from the
TaktOS repository:

```sh
python3 test/check_rv32_configs.py --iosonata-root ../IOsonata
```

## Diagnostic cycle counter

The INTMTX library defines `TAKT_RV32_INTMTX` for its own C, C++ and
assembly builds. The optional kernel wake-trace timestamps read MPCCR
(CSR 0x7E2), not the unsupported ESP32-C3/C6 `mcycle` CSR. CLINT and CLIC
retain `mcycle`. No HAL call or runtime counter selection is needed.
The target startup must enable MPCCR, as IOsonata does. Normal builds
without `TAKTOS_WAKE_TRACE_ENABLE` execute no diagnostic reads.
GCC 15.2.0 compile/disassembly checks confirm MPCCR on INTMTX IMC and
IMAC, mcycle on CLINT and CLIC, and neither CSR in non-trace builds.
RV32 wake-trace hardware operation has not been validated.

On C6, the observed boot-ROM `mideleg` value 0x111 delegates inputs 0,
4 and 8, not the scheduler inputs 3 and 9. INTMTX initialization still
clears the target-supplied mask for inputs 3 and 9 to guarantee machine-mode
ownership independently of the initial state. C3 supplies zero, so it
does not access that CSR.

## Floating-point context

| ISA | ABI | Saved context frame |
| --- | --- | ---: |
| IMC / IMAC | ilp32 | 144 bytes |
| IMAFC | ilp32f | 288 bytes |
| IMAFDC | ilp32d | 416 bytes |

F and D use hardware floating-point registers; the context entry eagerly
saves and restores all 32 registers and fcsr. IMC/IMAC use software
floating-point and do not execute FP instructions. The target must
enable the FPU before executing hardware-FP code. No FP-specific
changes are required in the portable scheduler. Use the matching
FP ABI across all linked libraries and allocate thread stacks with
TAKTOS_THREAD_MEM_SIZE, allowing for interrupt call depth.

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

Machine software IRQ 3 enters `MSIP_IRQHandler` directly. It saves the
full thread context, clears the software interrupt using the configured
address and value, and acknowledges the request after the I/O fence.
It switches to the preselected thread without calling C. The hardware
vector selects the handler; no cause dispatch is needed on this path.

The timer vector calls `TaktArchTickHandler` with the integer caller-saved
registers, trap state and any floating-point context protected. The ABI
preserves the other integer registers. The timer always returns to the
same thread frame, pending MSIP if a switch is needed. Both entries
preserve `mcause` for CLIC. Ports that route both interrupts to
`TaktArchTrapEntry` can still use the shared entry.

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

## Switch and queue measurements

With separate switch and tick entries and xPack RISC-V GCC 15.2.0 at `-Os`,
the linked Pico 2 `Release_USB` and C6 `Release` software interrupt paths
went from 106 to 93 instructions (entry through `mret`, including the
former dispatcher). These are instruction counts, not cycle measurements.

In the same images the 16-byte queue copy changed from a byte loop in
`memcpy` to four aligned word loads and stores. The KVB queue test also
compares the payload. The hardware runs compare each board with its own
baseline at the same clock and compiler settings.

| KVB measurement | [Pico 2 Hazard3, 150 MHz](../KVB/Targets/RP235x/TaktOS_RP235xA_RISCV_KvbSuite/README.md) | [ESP32-C6, 160 MHz](../KVB/Targets/ESP32C6/TaktOS_ESP32C6_KvbSuite/README.md) |
|---|---:|---:|
| Cooperative yields/s | +12.8% | +12.5% |
| Queue send/receive pairs/s | +61.7% | +66.2% |
| Queue wake, pass 2 (cycles) | 411 to 293 | 488 to 337 |
| Interrupt callback to thread, average (cycles) | 385 to 359 | 391 to 365 |
| Interrupt callback to thread, maximum (cycles) | 1,745 to 2,086 | 994 to 969 |

Both boards saved 26 cycles on average from the callback to the waiting
thread. The maximum occurred on sample 1 in all four runs and increased
only on the Pico 2. The interrupt sources differ: TIMER0 alarm 0 on
Pico 2 and FROM_CPU_INTR1 on C6.

## Validation

All 24 managed architecture configurations build in Eclipse Embedded CDT
(three architectures, four ISA variants, two build profiles). The managed
KVB builds link for RP235xA/B Hazard3 (`Release_USB`), C3, C6 and R9A02
(`Release`), and C6 (`Release_WakeIRAM`). The C6 wake-IRAM placement
regression also passes.

The CLINT QEMU regression covers normal, inline and shared-entry builds
for each ISA. IMC and IMAC pass 6,084 checks each. The F and D variants
pass 6,153 checks each, including all FP registers and fcsr across
preemption. Omitting the target-data provider fails at link time as
intended. There is no F/D MCU hardware validation yet.

Pico 2 Hazard3 and ESP32-C6 passed all 12 KVB tests before and after the
switch and queue changes. ESP32-C3 passed all 12 in Release on 2026-12-07,
before those changes. The maintainer also confirmed the unchanged IOsonata
UART PRBS TX with TaktOS example works on C3 and C6 (receiver statistics
not supplied).
R9A02 hardware validation is deferred because the board is defective.

See [C3 KVB](../KVB/Targets/ESP32C3/TaktOS_ESP32C3_KvbSuite/README.md),
[C6 KVB](../KVB/Targets/ESP32C6/TaktOS_ESP32C6_KvbSuite/README.md),
[R9A02 KVB](../KVB/Targets/R9A02G021/TaktOS_R9A02G021_KvbSuite/README.md)
and the [QEMU regression](../test/qemu_rv32/README.md).

## RP235x Hazard3 integration

RP235x core 0 uses the existing CLINT `Debug_imac` / `Release_imac`
libraries without changes to the kernel or context frame. IOsonata supplies
startup, a RAM vector table with weak MSIP/MTIP entries, and the existing
required target data. SIO MTIME counts a 1 MHz crystal-derived reference;
the core-local MTIMECMP drives machine timer IRQ 7. SIO software IRQ core 0
uses distinct write-one set and clear bits in one register. TIMER0 and
TIMER1 remain HAL peripherals. Ordinary ISRs must remain non-nesting.

Use the [Pico 2 KVB project](../KVB/Targets/RP235x/TaktOS_RP235xA_RISCV_KvbSuite/README.md)
for RP235xA and the [RP235xB project](../KVB/Targets/RP235x/TaktOS_RP235xB_RISCV_KvbSuite/README.md)
for RP235xB. Both share the benchmark sources and CLINT library. The
application linker script selects 4 MiB (RP2350) or 2 MiB (RP2354) flash.
The IOsonata UART PRBS TaktOS example still awaits a hardware run.
