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

The project compiles the shared KVB runner, board configuration and target
IRQ probe. It links prebuilt TaktOS_RV32 and IOsonata MCU libraries. It does
not compile kernel context fragments, chip adapters or a replacement vector
table. The target platform function calls IOsonata's RiscvCoreTimerInit,
then supplies the returned information as TaktRiscvCfg_t data to TaktOSInit.

## Dependencies

Build these in the same configuration (Debug or Release) first:

- `IOsonata_R9A02G021`: `IOsonata/RISCV/Renesas/R9A02/R9A02G021/lib/ioc`
- `TaktOS_RV32`: `RISCV/rv32/ioc` (rv32imac, the Debug and Release configurations)

Path variables: `iosonata_loc` (folder that holds `IOsonata`) and
`iocomposer_home`.

## How the interrupts are wired

IOsonata startup owns the vector table. Its weak MSIP_IRQHandler and
MTIP_IRQHandler entries resolve to complete handlers in the TaktOS archive.
All other entries remain IOsonata handlers. TaktOS never writes mtvec/mtvt.
Both libraries use the documented mscratch interrupt-stack convention.
The KVB platform supplies static IRQ storage; driver stack depth no longer
changes the idle-thread allocation or requires a kernel rebuild.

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

## Validation

The generic RV32 QEMU regression covers static-library linking, preserved
vector ownership, nested IRQ stack use and kernel wake/wait behavior.
This revised MCU integration still needs a KVB run on the board.

R9A02G021 CLIC behavior and memory headroom remain unverified on silicon.
The software interrupt must stay at the lowest nonzero level; the tick and
all kernel-aware driver interrupts run above it.
