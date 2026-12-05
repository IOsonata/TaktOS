# RV32 library integration regression

```sh
IOSONATA=/path/to/IOsonata NEWLIB_INCLUDE=/path/to/newlib/include bash build.sh test.elf
qemu-system-riscv32 -M virt -bios none -nographic -kernel test.elf
```

The compiler prefix defaults to `riscv64-unknown-elf-`; override it through
`CROSS_COMPILE`. The test builds a static TaktOS archive first, then links
application startup and tests against that archive. Newlib headers supply
C declarations; the test includes its own small freestanding C routines.

The board vector table provides the two kernel slots. TaktOSInit must leave
mtvec unchanged. UART transmit-empty interrupts exercise ISR signal and queue
operations, using IOsonata's ordinary interrupt entry helpers. An ecall from
each UART handler exercises nested entry on the active IRQ stack. The test
checks ISR detection and stack bounds at both levels. Scheduler tests cover
signal timeouts, immediate/no-wait operations, repeated wakeups, queue waits,
message priority ordering, and idle-thread timer wakeups.

This tests standard RV32 CLINT behavior on QEMU. CLIC register programming
and the two MCU integrations additionally need their target hardware runs.
