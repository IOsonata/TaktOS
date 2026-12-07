# Cortex-M55 context regression

Build with GNU Arm and CMSIS headers, then run:

```sh
CMSIS=/path/to/CMSIS/Core/Include bash build.sh test.elf
qemu-system-arm -M mps3-an547 -nographic -semihosting-config enable=on,target=native -kernel test.elf
```

Exit status 0 is a pass; 1 is a failure. Two tasks write different patterns
to Q0-Q7 and VPR, block for one tick, then verify all 32 aliased S registers
and VPR. Each task repeats 200 times. An integer-only task and the idle task
exercise transitions between basic and extended exception frames. The test
also checks PSPLIM and the default SysTick priority.

No application MVE or stack-limit configuration macro is needed. This is an
emulator regression, not a measurement of silicon timing. `CPPFLAGS` and
`LDFLAGS` may supply include/library paths for a relocated toolchain.
