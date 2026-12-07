/* Two independent threads load and snapshot all F registers and fcsr.
 * No C call occurs between loading and saving the hardware state. */
#if defined(__riscv_flen)
	.section .text.FpContextProbe,"ax"
	.global FpContextProbe
	.type FpContextProbe, %function
	.align 2
FpContextProbe:
	lw t0, 0(a0) // expected register image
	lw t1, 4(a0) // observed register image
	lw t2, 8(a0) // optional peer completion flag
	lw t3, 12(a0) // expected fcsr
	csrw fcsr, t3
	.irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
#if __riscv_flen == 64
	fld f\n, (8 * \n)(t0)
#else
	flw f\n, (4 * \n)(t0)
#endif
	.endr
	li t3, 1
	sw t3, 16(a0) // ready
	fence rw, rw
	beqz t2, 2f
1:	lw t3, 0(t2)
	beqz t3, 1b // wait for preempting thread to use the FPU and exit
2:	fence rw, rw
	.irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
#if __riscv_flen == 64
	fsd f\n, (8 * \n)(t1)
#else
	fsw f\n, (4 * \n)(t1)
#endif
	.endr
	csrr t3, fcsr
	sw t3, 24(a0)
	li t3, 1
	sw t3, 20(a0) // complete
	fence rw, rw
	tail TaktOSThreadExit
	.size FpContextProbe, . - FpContextProbe
#endif
