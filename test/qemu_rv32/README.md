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
IMC runs each pass 6,077 checks with zero failures on the production CLINT
implementation. Set CHECK_TARGET_LINK=1 to also check that omission of
the target data is a link error. These runs validate the
shared RV32 code, not C3 peripheral hardware.

The board owns mtvec and the vector table. Software interrupts enter the
kernel's complete context handler; the standard CLINT timer vector enters
`TaktArchTrapEntry`. An ordinary compiler-generated C machine interrupt
handler services UART transmit-empty interrupts and calls ISR-safe signal
and queue operations. The test checks ISR detection, untouched mscratch,
vector ownership, immediate/no-wait operations, timeouts, repeated wakeups,
queue waits, message priority ordering, and idle-thread timer wakeups.

MPP-based ISR detection requires non-nesting handlers. This test does not
validate nested CLIC operation or the INTMTX and CLIC target integration; those need
runs on their target MCUs.
