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

## Application sources

The project links the reusable TaktOS_RV32_CLIC archive and the IOsonata MCU
archive. TaktOS implements MTIMER with CLIC directly; the HAL supplies
only target data and startup clocks/vectors. The application platform
source contains benchmark identification and the interrupt probe.
Clean-build both archives. Hardware validation of the new CLIC/MTIMER
implementation is deferred (defective board, 2026-12-07).

## Dependencies

Build these first, selecting Debug/Release for IOsonata and
Debug_imac/Release_imac for TaktOS:

- `IOsonata_R9A02G021`: `IOsonata/RISCV/Renesas/R9A02/R9A02G021/lib/ioc`
- `TaktOS_RV32_CLIC`: `RISCV/rv32/clic/ioc` (rv32imac, Debug_imac and Release_imac)

Path variables: `iosonata_loc` (folder that holds `IOsonata`) and
`iocomposer_home`.

## How the interrupts are wired

IOsonata owns startup and vectors. Its weak `MSIP_IRQHandler` resolves to
the complete context-switch handler from the TaktOS archive; its MTIP
handler supplies the scheduler tick. Other vectors remain IOsonata's. TaktOS leaves mtvec, mtvt and mscratch
untouched. Interrupt handlers execute on the interrupted thread stack.

| Item | Value |
| --- | --- |
| software interrupt | MSIP 0xE6000FFC, 0 raises, 1 clears |
| thread switch | CLIC ID 3, level 1 |
| scheduler tick | MTIMER (ICLK), CLIC ID 7 |
| tick priority | TaktOS 1..31 maps to CLIC levels 2..15; default 2 |
| UART | level 6 |
| interrupt probe | CLIC ID 50 (IELSR31), level 4 |

ISR detection uses CLIC's current interrupt level, including nested handlers.
All kernel-aware interrupts must run above the software-interrupt level 1.
TaktOS owns MTIMER while the scheduler is running; all TAU channels
remain available to applications. Keep ICLK fixed while running. Thread stack sizes must cover nested ISR depth.

## Validation

The generic RV32 QEMU regression covers archive linking, vector ownership,
ordinary ISR wakeups and timed waits. The revised MCU integration needs a
KVB run on the board, including stack high-water and latency measurements.
Emulation does not establish MCU timer routing or hardware timing.
