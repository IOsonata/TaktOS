# TaktOS_ESP32C6_KvbSuite

KVB benchmark and validation suite running on TaktOS (RV32 port, core-local
timer at chip-given addresses) for the Espressif ESP32-C6-DevKitC-1. The suite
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

The project compiles the shared KVB runner, board configuration and target
IRQ probe. It links prebuilt TaktOS_RV32 and IOsonata MCU libraries. It does
not compile kernel context fragments, chip adapters or a replacement vector
table. The target platform function calls IOsonata's RiscvCoreTimerInit,
then supplies the returned information as TaktRiscvCfg_t data to TaktOSInit.

## Dependencies

Build these in the same configuration (Debug or Release) first:

- `IOsonata_ESP32C6`: `IOsonata/RISCV/Espressif/ESP32C/ESP32C6/lib/ioc`
- `TaktOS_RV32`: `RISCV/rv32/ioc` (rv32imac, the Debug and Release configurations)

Path variables: `iosonata_loc` (folder that holds `IOsonata`) and
`iocomposer_home`.

The IOsonata library is built as rv32imc, the TaktOS library and this project
as rv32imac. The chip has the A extension, the objects link together.

## How the interrupts are wired

IOsonata startup owns the vector table. Its weak MSIP_IRQHandler and
MTIP_IRQHandler entries resolve to complete handlers in the TaktOS archive.
All other entries remain IOsonata handlers. TaktOS never writes mtvec/mtvt.
Both libraries use the documented mscratch interrupt-stack convention.
The KVB platform supplies static IRQ storage; driver stack depth no longer
changes the idle-thread allocation or requires a kernel rebuild.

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

`TaktOSInIsr()` uses the shared mscratch IRQ-stack convention. It does not
depend on the core implementing user mode.

## Validation

The generic RV32 QEMU regression covers static-library linking, preserved
vector ownership, nested IRQ stack use and kernel wake/wait behavior.
This revised MCU integration still needs a KVB run on the board.

The earlier ESP32-C6 implementation was reported to pass 12/12 KVB tests
in December 2026. Those results establish the hardware timer addresses and
clock source used here; they do not validate this revised implementation or
provide its latency figures. Wake tracing still requires a standard mcycle
CSR and must stay disabled on this core.
