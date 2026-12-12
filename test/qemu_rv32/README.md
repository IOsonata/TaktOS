# RV32 library integration regression

```sh
NEWLIB_INCLUDE=/path/to/newlib/include bash build.sh test.elf
qemu-system-riscv32 -M virt -bios none -nographic -kernel test.elf
```

The compiler prefix defaults to `riscv64-unknown-elf-`; override it through
`CROSS_COMPILE`. The test builds a static TaktOS archive, then links its own
startup and test code against it. Newlib supplies declarations; small
freestanding routines supply the required C functions. The test-local target.cpp supplies only target data. The library uses
the same production CLINT tick and interrupt dispatch as other CLINT targets.
No HAL is needed for this regression.

To exercise the C3 instruction set, build with `RISCV_ARCH=rv32imc_zicsr`
and run QEMU with `-cpu rv32,a=false,zawrs=false`. Use
`CPPFLAGS=-DTAKT_INLINE_OPTIMIZATION` for the inline build. Normal and inline
IMC runs each pass 6,084 checks with zero failures on the production CLINT
implementation. Set CHECK_TARGET_LINK=1 to also check that omission of
the target data is a link error. These runs validate the
shared RV32 code, not C3 peripheral hardware.

The board owns mtvec and the vector table. IRQ 3 enters `MSIP_IRQHandler`
and IRQ 7 enters `MTIP_IRQHandler`. Build with
`CPPFLAGS=-DTEST_SHARED_TRAP_ENTRY` to exercise the compatibility path
that sends both interrupts to `TaktArchTrapEntry` instead.
An ordinary compiler-generated C machine interrupt
handler services UART transmit-empty interrupts and calls ISR-safe signal
and queue operations. The test checks ISR detection, untouched mscratch,
vector ownership, immediate/no-wait operations, timeouts, repeated wakeups,
queue waits, message priority ordering, and idle-thread timer wakeups.
One-slot queues check the complete payload and the surrounding words
for 4, 8, 12, 16, 20, 32 and 68-byte messages.

MPP-based ISR detection requires non-nesting handlers. This test does not
validate nested CLIC operation or the INTMTX and CLIC target integration; those need
runs on their target MCUs.

## Floating-point variants

The managed architecture projects use explicit ISA and ABI names. To
exercise hardware floating-point context in QEMU, pass both the ISA and ABI:

```sh
RISCV_ARCH=rv32imafc_zicsr RISCV_ABI=ilp32f bash build.sh test-f.elf
qemu-system-riscv32 -M virt -cpu rv32,f=true,d=false -bios none -nographic -kernel test-f.elf
RISCV_ARCH=rv32imafdc_zicsr RISCV_ABI=ilp32d bash build.sh test-d.elf
qemu-system-riscv32 -M virt -cpu rv32,f=true,d=true -bios none -nographic -kernel test-d.elf
```

The F and D tests enable the FPU at target startup, load distinct values
into all 32 floating-point registers and fcsr in two threads, and verify
their contents after timer-driven preemption. Each variant passes 6,153
checks in QEMU. The integer IMC and IMAC variants each pass 6,084 checks.
This does not validate FPU operation on MCU hardware.
