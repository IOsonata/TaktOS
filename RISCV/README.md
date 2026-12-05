# TaktOS RV32 architecture library

`RISCV/rv32/ioc` builds the reusable RV32 archive. It contains context save,
context restore, first-thread launch, and architecture-level CLINT/CLIC tick
and software-interrupt handling. It contains no MCU startup, vector table,
chip initialization, or HAL dependency.

The HAL owns reset, clocks, mtvec, mtvt, peripheral routing and ordinary IRQ
entries. IOsonata supplies those functions for the reference MCU targets.
Another HAL can use the same TaktOS archive by meeting the entry requirements
below. Application configuration is data passed to `TaktOSInit()`.

## Interrupt entries

The HAL vector entries for the machine software and timer interrupts enter
`MSIP_IRQHandler` and `MTIP_IRQHandler` directly. These are complete handlers
in the architecture archive. The HAL must pass all registers intact; it must
not save part of TaktOS's private context frame. A direct-mode trap dispatcher
must likewise dispatch these two causes before building its own frame.

TaktOS never writes mtvec or mtvt. `HandlerBaseAddr` must be zero on RV32.
Other interrupts and exceptions stay with the HAL. The kernel handler section
is `.irq.text.TaktArchTrapEntry`; the HAL linker script places it within jump
range of its vector table. IOsonata places this section in executable RAM on
ESP32-C6, so its vector slots can branch directly to the complete handlers.

The software interrupt must run after all ordinary handlers. CLINT handlers
keep MIE clear. CLIC uses a hardware-vectored software interrupt at the lowest
nonzero level; every ISR that can call TaktOS must run above that level.
The context frame preserves mcause as well as mepc and mstatus, including
CLIC's previous interrupt level on exception return.

## Interrupt stack

Provide a separate, static, 16-byte-aligned IRQ stack in `TaktRiscvCfg_t`.
TaktOSInit rejects a missing, misaligned or smaller-than-256-byte buffer.
The application must size it for its deepest nested ISR chain; 256 bytes is
only a validation minimum, not a guarantee for arbitrary handlers.

All entries share the RV32 machine-mode stack convention:

- In thread context, mscratch holds the IRQ stack top.
- An outer entry switches to that stack and clears mscratch.
- A nested entry sees zero and stays on the active IRQ stack.
- Exception return restores the prior mscratch and SP.

This reserves mscratch for interrupt stack use. IOsonata's `riscv_irq.h`
implements ordinary caller-save IRQ entries using this convention. A HAL
with its own entries can implement the same convention independently.
Raw application interrupt entries must also follow it.

Only the fixed thread context frame is saved on the interrupted thread's
stack. Tick processing and driver handlers use the IRQ stack. Idle remains
small; ISR depth does not require rebuilding TaktOS. `TaktOSInIsr()` uses the
same convention and requires no optional CSR or user-mode implementation.

## Runtime configuration

RV32 requires `TaktOSCfg_t.pArchCfg` pointing to `TaktRiscvCfg_t` from
`TaktRiscvConfig.h`. TaktOSInit copies the configuration; IRQ stack storage
must remain valid for the kernel lifetime. The HAL initializes the timer's
clock and routing before TaktOSInit. The kernel arms the compare and enables
its two interrupt inputs at TaktOSStart.

Example data for a standard hart-0 CLINT after HAL initialization:

```cpp
alignas(16) static uint8_t irqStack[1024];
TaktRiscvCfg_t arch = {};
arch.MtimeAddr = 0x0200BFF8u;
arch.MtimecmpAddr = 0x02004000u;
arch.SoftIntTrigVal = 1u;
arch.pIrqStack = irqStack;
arch.IrqStackSize = sizeof(irqStack);

TaktOSCfg_t cfg = {};
cfg.KernClockHz = 10000000u; // Actual MTIME frequency from the HAL.
cfg.SoftIntAddr = 0x02000000u;
cfg.pArchCfg = &arch;
TaktOSErr_t result = TaktOSInit(&cfg);
```

A nonzero `ClicBase` selects CLIC in the same archive. Its two control bytes
come from runtime configuration. Interrupt IDs default to 3 and 7 when zero.
CLINT priority is fixed; CLIC uses `SoftIntCtl` and `TimerIntCtl`.

Blocking calls wait for acknowledgement by the software-interrupt handler.
They do not depend on trigger-register read-back or trigger polarity.

The KVB targets use IOsonata's `RiscvCoreTimerInit()` to obtain MCU register
information and initialize the core timer. KVB translates that information
into TaktOS configuration data. Neither library includes the other's headers.
There are no chip callbacks from TaktOSInit.

## Projects and validation

- Build `TaktOS_RV32` once per ISA/ABI and build profile, then link it into
  applications. The managed project contains all kernel sources.
- ESP32-C6 and R9A02G021 KVB projects compile application tests and configuration,
  and link the architecture archive plus their IOsonata MCU archive.
- `test/qemu_rv32` tests the archive with a board-owned vector table, nested
  interrupts, separate IRQ stack, signal/queue operations and timed waits.
- CLIC and MCU-specific clock/routing changes still need target hardware runs.
- The old `esp32c3` directory remains an earlier experimental sketch, not the
  generic RV32 library or a reference for adding MCU startup to TaktOS.
- Wake tracing currently reads mcycle; leave it disabled on cores such as
  ESP32-C6 that use a vendor cycle counter.
