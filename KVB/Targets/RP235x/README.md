# RP235x KVB

Select the package and CPU, then import the project's `ioc/` directory into
IOcomposer. Pico 2 uses RP235xA. All four projects run on core 0 at 150 MHz
with a 1 kHz kernel tick. They share the board configuration, the TIMER0
interrupt probe and the benchmark sources.

| Package | CPU | KVB project | IOsonata library |
|---|---|---|---|
| RP2350A, RP2354A | Cortex-M33 | [TaktOS_RP235xA_ARM_KvbSuite](TaktOS_RP235xA_ARM_KvbSuite/ioc/) | `IOsonata_RP235xA` |
| RP2350A, RP2354A | Hazard3 | [TaktOS_RP235xA_RISCV_KvbSuite](TaktOS_RP235xA_RISCV_KvbSuite/ioc/) | `IOsonata_RP235xA_RISCV` |
| RP2350B, RP2354B | Cortex-M33 | [TaktOS_RP235xB_ARM_KvbSuite](TaktOS_RP235xB_ARM_KvbSuite/ioc/) | `IOsonata_RP235xB` |
| RP2350B, RP2354B | Hazard3 | [TaktOS_RP235xB_RISCV_KvbSuite](TaktOS_RP235xB_RISCV_KvbSuite/ioc/) | `IOsonata_RP235xB_RISCV` |

Remove the old RP2350 KVB projects from the Eclipse workspace without
deleting files, then import the new projects. Rebuild the IOsonata libraries
first. The Arm builds need the RP235x vector table with replaceable PendSV
and SysTick handlers.

## Build

Keep `IOsonata`, `external` and `TaktOS` as siblings. The managed projects
also search the IOcomposer installation. Import the package library from
`IOsonata/<ARM or RISCV>/RPI/RP23/<RP235xA or RP235xB>/lib/ioc` and the
kernel library listed below. The register headers come from `external/pico-sdk`.

| Library project | Debug | Release | Release_USB |
|---|---|---|---|
| Selected IOsonata library | Debug | Release | Release |
| Arm: `TaktOS/ARM/cm33/ioc` | Debug | Release | Release |
| RISC-V: `TaktOS/RISCV/rv32/clint/ioc` | Debug_imac | Release_imac | Release_imac |

Arm uses the soft-float `TaktOS_M33` archive. Hazard3 uses the RV32IMAC/ILP32
`TaktOS_RV32_CLINT` archive. Select the flash script in the application
linker settings. Scripts are shared by A and B under the corresponding
IOsonata `RPI/RP23/ldscript` directory.

| Flash | Arm | RISC-V |
|---|---|---|
| RP2350, 4 MiB external (default) | `gcc_rp2350.ld` | `gcc_rp2350_riscv.ld` |
| RP2354, 2 MiB in-package | `gcc_rp2354.ld` | `gcc_rp2354_riscv.ld` |

Check the fitted flash, 12 MHz crystal, pin assignments and board name on
other boards. The build creates ELF, BIN and UF2. Copy the UF2 to the
BOOTSEL drive. The image type selects the CPU.

## Capture

For USB, flash the `Release_USB` UF2, then capture the native CDC
port on macOS (substitute the port assigned to the board):

```sh
python3 -m serial.tools.miniterm --raw /dev/cu.usbmodem14101 115200 | tee pico2-kvb.log
```

Wait for `Press Enter to start KVB`, then press Enter once. A probe that
only asserts DTR cannot start the kernel. If the terminal missed the prompt,
Enter still works. An automated capture should assert DTR and send CR or LF
once it is reading. The console prints `KVB USB console ready, starting kernel`
before the scheduler starts. Capture from `[KVB] BEGIN RUN` through
`[KVB] SUMMARY` and `[KVB] END RUN`, then press Ctrl+] to quit miniterm.
Reset the board for another run.

USB and UART use buffered IOsonata SysLog. The runner flushes each batch
before the next measurement. If DTR drops, the next USB flush waits for the
port to reopen. Keep the cable connected throughout the run. Data already
sent to the host is not replayed over USB.

UART0 uses GP0 TX, GP1 RX, common ground, 1,000,000 baud, 8-N-1 and DMA.
The UART builds start automatically and print live. With the adapter's TX
wired to GP1, press Enter to replay the log from RAM after the run. An Enter
received during the run is serviced after the summary and END RUN. For timing
measurements, avoid sending input during the tests. Each new request replays
the same run until reset. A TX-only connection requires capture before reset.

The UART history reserves 60,672 bytes for 16 tests with up to 16 metrics
each, including metadata and the summary. A replay reports truncation if
the output exceeds that space. The USB build omits this buffer.

## Timing and interrupts

IOsonata supplies startup and the interrupt table. On Arm, the kernel
uses PendSV for context switching and SysTick for the scheduler. Leave
IOsonata timer device 8 (SysTick) unused. KVB checks that DWT CYCCNT
advances. If unavailable, KVB uses the 1 MHz TIMER1 counter through
IOsonata timer device 4 and reports microseconds instead of CPU cycles.

On Hazard3, KVB reads `mcycle`. The kernel uses SIO MTIME at 1 MHz and
the machine software and timer interrupts. Peripheral interrupts must
remain non-nesting.

Both CPUs use TIMER0 alarm 0 for the IRQ test. The handle is disabled, so
the callback runs only when KVB forces INTF. Trigger-to-thread timing
includes alarm setup and IOsonata interrupt dispatch.

## Validation

All four managed projects built in Debug, Release and Release_USB with
both flash scripts. Link maps and image checks covered the library paths,
boot blocks and interrupt vectors. The RISC-V linker still reports the
existing executable RAM segment warning.

On Pico 2 (RP235xA), the [Cortex-M33 Release_USB run](TaktOS_RP235xA_ARM_KvbSuite/README.md)
passed all 12 tests and completed 64 interrupt probes without errors.
The [Hazard3 USB run](TaktOS_RP235xA_RISCV_KvbSuite/README.md) also passed
12/12 before the library split. Hardware results are still pending for
the reorganized Hazard3 project and both RP235xB projects.
