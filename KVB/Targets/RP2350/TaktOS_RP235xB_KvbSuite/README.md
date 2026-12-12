# RP235xB Hazard3 KVB

Import this directory's `ioc/` project for RP2350B or RP2354B. It sets
`PICO_RP2350A=0` and links `IOsonata_RP235xB_RISCV`. Pico 2 uses the
[RP235xA project](../TaktOS_RP2350_KvbSuite/README.md).

| Project | Debug | Release | Release_USB |
|---|---|---|---|
| `IOsonata/RISCV/RPI/RP23/RP235xB/lib/ioc` | `Debug` | `Release` | `Release` |
| `TaktOS/RISCV/rv32/clint/ioc` | `Debug_imac` | `Release_imac` | `Release_imac` |
| `TaktOS_RP235xB_KvbSuite` | `Debug` | `Release` | `Release_USB` |

The default `gcc_rp2350_riscv.ld` assumes 4 MiB external flash. For RP2354B
select `gcc_rp2354_riscv.ld` (2 MiB) in the application linker settings.
Use a 12 MHz crystal, UART0 on GP0/GP1 or native USB CDC. The shared
[capture instructions](../TaktOS_RP2350_KvbSuite/README.md) apply to both
packages. Only the RP2350A has been tested on hardware.
