# TaktOS_ESP32C6_KvbSuite

KVB benchmark and validation suite running on TaktOS (RV32 port, IOsonata
Timer for the scheduler tick) for the Espressif ESP32-C6-DevKitC-1. The suite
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

The project links the reusable TaktOS_RV32 archive and the IOsonata MCU
archive. Its platform source defines the existing `TaktOSTickInit` and
`TaktKernelHandlerAssign` functions. The former uses IOsonata's Timer API;
the latter selects ISR detection and software-interrupt polarity. The
portable `TaktOSCfg_t` is unchanged.

## Dependencies

Build these in the same configuration (Debug or Release) first:

- `IOsonata_ESP32C6`: `IOsonata/RISCV/Espressif/ESP32C/ESP32C6/lib/ioc`
- `TaktOS_RV32`: `RISCV/rv32/ioc` (rv32imac, the Debug and Release configurations)

Keep the `TaktOS` and `IOsonata` checkouts in the same parent directory.
Both Debug and Release use that sibling IOsonata checkout for headers,
linker scripts and the MCU archive. The project does not fall back to an
IOcomposer installation, which could contain a different header version.

After changing either checkout, clean and rebuild both libraries above,
then clean and rebuild this application. Matching headers and archives are
required: different `TimerDev_t` layouts can make a trigger call invoke the
wrong function even though linking succeeds.

The IOsonata library is built as rv32imc, the TaktOS library and this project
as rv32imac. The chip has the A extension, the objects link together.

## How the interrupts are wired

IOsonata owns startup and vectors. Its weak `MSIP_IRQHandler` resolves to
the complete context-switch handler from the TaktOS archive. Other vectors,
including MTIP, remain IOsonata's. TaktOS leaves mtvec, mtvt and mscratch
untouched. Interrupt handlers execute on the interrupted thread stack.

| Item | Value |
| --- | --- |
| software interrupt | MSIP 0x20001800, 1 raises, 0 clears, CPU interrupt 3 |
| scheduler tick | IOsonata Timer DevNo 0, TIMG0, trigger 0 |
| timer IRQ | matrix source 51, CPU interrupt 10 |
| tick priority | TaktOS 1..31 maps to hardware 1..15; default 1 |
| UART0 | matrix source 43, CPU interrupt 2, priority 1 |
| interrupt probe | FROM_CPU_INTR1, source 23, CPU interrupt 8, priority 4 |

The ordinary IOsonata handler keeps MIE clear, so a requested switch waits
for the handler to return. ISR detection uses MPP on this user-mode-capable
core with every task running in machine mode. This detection mode requires
non-nesting handlers. TimerInit owns timer clocks and routing; no CLINT
MTIME initialization is added.

## Validation

The generic RV32 QEMU regression covers archive linking, vector ownership,
ordinary ISR wakeups and timed waits. The revised MCU integration needs a
KVB run on the board, including stack high-water and latency measurements.
Emulation does not establish MCU timer routing or hardware timing.
