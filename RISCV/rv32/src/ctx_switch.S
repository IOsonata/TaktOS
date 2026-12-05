/* TaktOS RV32 context switch. MIT License, Copyright (c) 2026 I-SYST inc.
	* Complete machine software/timer interrupt entries, supplied by libTaktOS.
	* MCU vectors branch here without saving any part of the kernel frame.
	* Only the fixed context frame uses the interrupted stack. C dispatch uses
	* mscratch's IRQ stack; zero denotes an already active interrupt stack.
	* CLIC software interrupts must have the lowest nonzero interrupt level.
	*/

	.option arch, +c, +zicsr
#if defined(__riscv_flen) && (__riscv_flen >= 32)
	.option arch, +f
#endif
#if defined(__riscv_flen) && (__riscv_flen >= 64)
	.option arch, +d
#endif

#include "port_rv32.h"

#if defined(__riscv_flen) && (__riscv_flen == 64)
	.macro TAKT_FSAVE
	fsd     f0,  FRAME_F_BASE + 0*8(sp)
	fsd     f1,  FRAME_F_BASE + 1*8(sp)
	fsd     f2,  FRAME_F_BASE + 2*8(sp)
	fsd     f3,  FRAME_F_BASE + 3*8(sp)
	fsd     f4,  FRAME_F_BASE + 4*8(sp)
	fsd     f5,  FRAME_F_BASE + 5*8(sp)
	fsd     f6,  FRAME_F_BASE + 6*8(sp)
	fsd     f7,  FRAME_F_BASE + 7*8(sp)
	fsd     f8,  FRAME_F_BASE + 8*8(sp)
	fsd     f9,  FRAME_F_BASE + 9*8(sp)
	fsd     f10, FRAME_F_BASE + 10*8(sp)
	fsd     f11, FRAME_F_BASE + 11*8(sp)
	fsd     f12, FRAME_F_BASE + 12*8(sp)
	fsd     f13, FRAME_F_BASE + 13*8(sp)
	fsd     f14, FRAME_F_BASE + 14*8(sp)
	fsd     f15, FRAME_F_BASE + 15*8(sp)
	fsd     f16, FRAME_F_BASE + 16*8(sp)
	fsd     f17, FRAME_F_BASE + 17*8(sp)
	fsd     f18, FRAME_F_BASE + 18*8(sp)
	fsd     f19, FRAME_F_BASE + 19*8(sp)
	fsd     f20, FRAME_F_BASE + 20*8(sp)
	fsd     f21, FRAME_F_BASE + 21*8(sp)
	fsd     f22, FRAME_F_BASE + 22*8(sp)
	fsd     f23, FRAME_F_BASE + 23*8(sp)
	fsd     f24, FRAME_F_BASE + 24*8(sp)
	fsd     f25, FRAME_F_BASE + 25*8(sp)
	fsd     f26, FRAME_F_BASE + 26*8(sp)
	fsd     f27, FRAME_F_BASE + 27*8(sp)
	fsd     f28, FRAME_F_BASE + 28*8(sp)
	fsd     f29, FRAME_F_BASE + 29*8(sp)
	fsd     f30, FRAME_F_BASE + 30*8(sp)
	fsd     f31, FRAME_F_BASE + 31*8(sp)
	csrr    t0,  fcsr
	sw      t0,  FRAME_FCSR(sp)
	.endm
	.macro TAKT_FRESTORE
	lw      t0,  FRAME_FCSR(sp)
	csrw    fcsr, t0
	fld     f0,  FRAME_F_BASE + 0*8(sp)
	fld     f1,  FRAME_F_BASE + 1*8(sp)
	fld     f2,  FRAME_F_BASE + 2*8(sp)
	fld     f3,  FRAME_F_BASE + 3*8(sp)
	fld     f4,  FRAME_F_BASE + 4*8(sp)
	fld     f5,  FRAME_F_BASE + 5*8(sp)
	fld     f6,  FRAME_F_BASE + 6*8(sp)
	fld     f7,  FRAME_F_BASE + 7*8(sp)
	fld     f8,  FRAME_F_BASE + 8*8(sp)
	fld     f9,  FRAME_F_BASE + 9*8(sp)
	fld     f10, FRAME_F_BASE + 10*8(sp)
	fld     f11, FRAME_F_BASE + 11*8(sp)
	fld     f12, FRAME_F_BASE + 12*8(sp)
	fld     f13, FRAME_F_BASE + 13*8(sp)
	fld     f14, FRAME_F_BASE + 14*8(sp)
	fld     f15, FRAME_F_BASE + 15*8(sp)
	fld     f16, FRAME_F_BASE + 16*8(sp)
	fld     f17, FRAME_F_BASE + 17*8(sp)
	fld     f18, FRAME_F_BASE + 18*8(sp)
	fld     f19, FRAME_F_BASE + 19*8(sp)
	fld     f20, FRAME_F_BASE + 20*8(sp)
	fld     f21, FRAME_F_BASE + 21*8(sp)
	fld     f22, FRAME_F_BASE + 22*8(sp)
	fld     f23, FRAME_F_BASE + 23*8(sp)
	fld     f24, FRAME_F_BASE + 24*8(sp)
	fld     f25, FRAME_F_BASE + 25*8(sp)
	fld     f26, FRAME_F_BASE + 26*8(sp)
	fld     f27, FRAME_F_BASE + 27*8(sp)
	fld     f28, FRAME_F_BASE + 28*8(sp)
	fld     f29, FRAME_F_BASE + 29*8(sp)
	fld     f30, FRAME_F_BASE + 30*8(sp)
	fld     f31, FRAME_F_BASE + 31*8(sp)
	.endm

#elif defined(__riscv_flen) && (__riscv_flen == 32)
	.macro TAKT_FSAVE
	fsw     f0,  FRAME_F_BASE + 0*4(sp)
	fsw     f1,  FRAME_F_BASE + 1*4(sp)
	fsw     f2,  FRAME_F_BASE + 2*4(sp)
	fsw     f3,  FRAME_F_BASE + 3*4(sp)
	fsw     f4,  FRAME_F_BASE + 4*4(sp)
	fsw     f5,  FRAME_F_BASE + 5*4(sp)
	fsw     f6,  FRAME_F_BASE + 6*4(sp)
	fsw     f7,  FRAME_F_BASE + 7*4(sp)
	fsw     f8,  FRAME_F_BASE + 8*4(sp)
	fsw     f9,  FRAME_F_BASE + 9*4(sp)
	fsw     f10, FRAME_F_BASE + 10*4(sp)
	fsw     f11, FRAME_F_BASE + 11*4(sp)
	fsw     f12, FRAME_F_BASE + 12*4(sp)
	fsw     f13, FRAME_F_BASE + 13*4(sp)
	fsw     f14, FRAME_F_BASE + 14*4(sp)
	fsw     f15, FRAME_F_BASE + 15*4(sp)
	fsw     f16, FRAME_F_BASE + 16*4(sp)
	fsw     f17, FRAME_F_BASE + 17*4(sp)
	fsw     f18, FRAME_F_BASE + 18*4(sp)
	fsw     f19, FRAME_F_BASE + 19*4(sp)
	fsw     f20, FRAME_F_BASE + 20*4(sp)
	fsw     f21, FRAME_F_BASE + 21*4(sp)
	fsw     f22, FRAME_F_BASE + 22*4(sp)
	fsw     f23, FRAME_F_BASE + 23*4(sp)
	fsw     f24, FRAME_F_BASE + 24*4(sp)
	fsw     f25, FRAME_F_BASE + 25*4(sp)
	fsw     f26, FRAME_F_BASE + 26*4(sp)
	fsw     f27, FRAME_F_BASE + 27*4(sp)
	fsw     f28, FRAME_F_BASE + 28*4(sp)
	fsw     f29, FRAME_F_BASE + 29*4(sp)
	fsw     f30, FRAME_F_BASE + 30*4(sp)
	fsw     f31, FRAME_F_BASE + 31*4(sp)
	csrr    t0,  fcsr
	sw      t0,  FRAME_FCSR(sp)
	.endm
	.macro TAKT_FRESTORE
	lw      t0,  FRAME_FCSR(sp)
	csrw    fcsr, t0
	flw     f0,  FRAME_F_BASE + 0*4(sp)
	flw     f1,  FRAME_F_BASE + 1*4(sp)
	flw     f2,  FRAME_F_BASE + 2*4(sp)
	flw     f3,  FRAME_F_BASE + 3*4(sp)
	flw     f4,  FRAME_F_BASE + 4*4(sp)
	flw     f5,  FRAME_F_BASE + 5*4(sp)
	flw     f6,  FRAME_F_BASE + 6*4(sp)
	flw     f7,  FRAME_F_BASE + 7*4(sp)
	flw     f8,  FRAME_F_BASE + 8*4(sp)
	flw     f9,  FRAME_F_BASE + 9*4(sp)
	flw     f10, FRAME_F_BASE + 10*4(sp)
	flw     f11, FRAME_F_BASE + 11*4(sp)
	flw     f12, FRAME_F_BASE + 12*4(sp)
	flw     f13, FRAME_F_BASE + 13*4(sp)
	flw     f14, FRAME_F_BASE + 14*4(sp)
	flw     f15, FRAME_F_BASE + 15*4(sp)
	flw     f16, FRAME_F_BASE + 16*4(sp)
	flw     f17, FRAME_F_BASE + 17*4(sp)
	flw     f18, FRAME_F_BASE + 18*4(sp)
	flw     f19, FRAME_F_BASE + 19*4(sp)
	flw     f20, FRAME_F_BASE + 20*4(sp)
	flw     f21, FRAME_F_BASE + 21*4(sp)
	flw     f22, FRAME_F_BASE + 22*4(sp)
	flw     f23, FRAME_F_BASE + 23*4(sp)
	flw     f24, FRAME_F_BASE + 24*4(sp)
	flw     f25, FRAME_F_BASE + 25*4(sp)
	flw     f26, FRAME_F_BASE + 26*4(sp)
	flw     f27, FRAME_F_BASE + 27*4(sp)
	flw     f28, FRAME_F_BASE + 28*4(sp)
	flw     f29, FRAME_F_BASE + 29*4(sp)
	flw     f30, FRAME_F_BASE + 30*4(sp)
	flw     f31, FRAME_F_BASE + 31*4(sp)
	.endm

#else
	.macro TAKT_FSAVE
	.endm
	.macro TAKT_FRESTORE
	.endm
#endif

	.extern g_TaktosCtx
	.extern TaktArchTrapDispatch

	.section .irq.text.TaktArchTrapEntry, "ax"
	.global TaktArchTrapEntry
	.type   TaktArchTrapEntry, %function
	.align  6

	.global MSIP_IRQHandler
	.global MTIP_IRQHandler
	.type MSIP_IRQHandler, %function
	.type MTIP_IRQHandler, %function
MSIP_IRQHandler:
MTIP_IRQHandler:
TaktArchTrapEntry:

	addi    sp, sp, -FRAME_SIZE
	sw      x5,  FRAME_T0(sp)

	csrr    x5,  mepc
	sw      x5,  FRAME_MEPC(sp)
	csrr    x5,  mstatus
	sw      x5,  FRAME_MSTATUS(sp)
	csrr    x5, mcause
	sw      x5, FRAME_MCAUSE(sp)

	sw      x1,  FRAME_RA(sp)
	sw      x3,  FRAME_GP(sp)
	sw      x4,  FRAME_TP(sp)

	sw      x6,  FRAME_T1(sp)
	sw      x7,  FRAME_T2(sp)
	sw      x10, FRAME_A0(sp)
	sw      x11, FRAME_A1(sp)
	sw      x12, FRAME_A2(sp)
	sw      x13, FRAME_A3(sp)
	sw      x14, FRAME_A4(sp)
	sw      x15, FRAME_A5(sp)
	sw      x16, FRAME_A6(sp)
	sw      x17, FRAME_A7(sp)
	sw      x28, FRAME_T3(sp)
	sw      x29, FRAME_T4(sp)
	sw      x30, FRAME_T5(sp)
	sw      x31, FRAME_T6(sp)
	sw      x8,  FRAME_S0(sp)
	sw      x9,  FRAME_S1(sp)
	sw      x18, FRAME_S2(sp)
	sw      x19, FRAME_S3(sp)
	sw      x20, FRAME_S4(sp)
	sw      x21, FRAME_S5(sp)
	sw      x22, FRAME_S6(sp)
	sw      x23, FRAME_S7(sp)
	sw      x24, FRAME_S8(sp)
	sw      x25, FRAME_S9(sp)
	sw      x26, FRAME_S10(sp)
	sw      x27, FRAME_S11(sp)

	TAKT_FSAVE

	mv      s0, sp
	csrrw   s1, mscratch, zero
	beqz    s1, 1f
	mv      sp, s1
1:
	call    TaktArchTrapDispatch
	mv      sp, s0
	csrw    mscratch, s1
	beqz    a0, TaktArchRestoreAndReturn
	beqz    s1, TaktArchRestoreAndReturn

	la      t0, g_TaktosCtx
	lw      t1, CTX_CURRENT(t0)
	sw      sp, TCB_SP(t1)
	lw      t2, CTX_NEXT_THREAD(t0)
	sw      t2, CTX_CURRENT(t0)
	lw      sp, TCB_SP(t2)

TaktArchRestoreAndReturn:

#if defined(__riscv_flen)
	li      t0, (1 << 13)
	csrs    mstatus, t0
#endif
	TAKT_FRESTORE

	lw      x5, FRAME_MCAUSE(sp)
	csrw    mcause, x5
	lw      x5,  FRAME_MEPC(sp)
	csrw    mepc, x5
	lw      x5,  FRAME_MSTATUS(sp)
	csrw    mstatus, x5

	lw      x1,  FRAME_RA(sp)
	lw      x3,  FRAME_GP(sp)
	lw      x4,  FRAME_TP(sp)
	lw      x6,  FRAME_T1(sp)
	lw      x7,  FRAME_T2(sp)
	lw      x10, FRAME_A0(sp)
	lw      x11, FRAME_A1(sp)
	lw      x12, FRAME_A2(sp)
	lw      x13, FRAME_A3(sp)
	lw      x14, FRAME_A4(sp)
	lw      x15, FRAME_A5(sp)
	lw      x16, FRAME_A6(sp)
	lw      x17, FRAME_A7(sp)
	lw      x28, FRAME_T3(sp)
	lw      x29, FRAME_T4(sp)
	lw      x30, FRAME_T5(sp)
	lw      x31, FRAME_T6(sp)
	lw      x8,  FRAME_S0(sp)
	lw      x9,  FRAME_S1(sp)
	lw      x18, FRAME_S2(sp)
	lw      x19, FRAME_S3(sp)
	lw      x20, FRAME_S4(sp)
	lw      x21, FRAME_S5(sp)
	lw      x22, FRAME_S6(sp)
	lw      x23, FRAME_S7(sp)
	lw      x24, FRAME_S8(sp)
	lw      x25, FRAME_S9(sp)
	lw      x26, FRAME_S10(sp)
	lw      x27, FRAME_S11(sp)

	lw      x5,  FRAME_T0(sp)

	addi    sp,  sp, FRAME_SIZE
	mret

	.size TaktArchTrapEntry, . - TaktArchTrapEntry

	.section .text.TaktOSStartFirst, "ax"
	.global TaktOSStartFirst
	.type   TaktOSStartFirst, %function
	.align  2

TaktOSStartFirst:
	csrci   mstatus, 0x8

	la      t0, g_TaktIrqStackTop
	lw      t1, 0(t0)
	csrw    mscratch, t1

	la      t0, g_TaktosCtx
	lw      t1, CTX_NEXT_THREAD(t0)
	sw      t1, CTX_CURRENT(t0)
	lw      sp, TCB_SP(t1)

#if defined(__riscv_flen)
	li      t0, (1 << 13)
	csrs    mstatus, t0
#endif
	TAKT_FRESTORE

	lw      x5, FRAME_MCAUSE(sp)
	csrw    mcause, x5
	lw      x5,  FRAME_MEPC(sp)
	csrw    mepc, x5
	lw      x5,  FRAME_MSTATUS(sp)
	csrw    mstatus, x5

	lw      x1,  FRAME_RA(sp)
	lw      x3,  FRAME_GP(sp)
	lw      x4,  FRAME_TP(sp)
	lw      x6,  FRAME_T1(sp)
	lw      x7,  FRAME_T2(sp)
	lw      x10, FRAME_A0(sp)
	lw      x11, FRAME_A1(sp)
	lw      x12, FRAME_A2(sp)
	lw      x13, FRAME_A3(sp)
	lw      x14, FRAME_A4(sp)
	lw      x15, FRAME_A5(sp)
	lw      x16, FRAME_A6(sp)
	lw      x17, FRAME_A7(sp)
	lw      x28, FRAME_T3(sp)
	lw      x29, FRAME_T4(sp)
	lw      x30, FRAME_T5(sp)
	lw      x31, FRAME_T6(sp)
	lw      x8,  FRAME_S0(sp)
	lw      x9,  FRAME_S1(sp)
	lw      x18, FRAME_S2(sp)
	lw      x19, FRAME_S3(sp)
	lw      x20, FRAME_S4(sp)
	lw      x21, FRAME_S5(sp)
	lw      x22, FRAME_S6(sp)
	lw      x23, FRAME_S7(sp)
	lw      x24, FRAME_S8(sp)
	lw      x25, FRAME_S9(sp)
	lw      x26, FRAME_S10(sp)
	lw      x27, FRAME_S11(sp)
	lw      x5,  FRAME_T0(sp)

	addi    sp,  sp, FRAME_SIZE
	mret

	.size TaktOSStartFirst, . - TaktOSStartFirst

	.end
