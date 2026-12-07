/* Test board owns its vectors. The library supplies complete kernel handlers. */
.section .init, "ax"
.global _start
_start:
 csrci mstatus, 8
 csrw mie, zero
 li t0, 0x12345678
 csrw mscratch, t0
.option push
.option norelax
 la gp, __global_pointer$
.option pop
 la sp, _stack_top
 la t0, TestVectors
 ori t0, t0, 1
 csrw mtvec, t0
 call main
1: j 1b

.section .vectors, "ax"
.option push
.option norvc
.balign 256
.global TestVectors
TestVectors:
 j TestIrqEntry
 j TestIrqEntry
 j TestIrqEntry
 j MSIP_IRQHandler
 j TestIrqEntry
 j TestIrqEntry
 j TestIrqEntry
 j TaktArchTrapEntry
 j TestIrqEntry
 j TestIrqEntry
 j TestIrqEntry
 j TestIrqEntry
.option pop
