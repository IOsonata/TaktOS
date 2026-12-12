/* TaktOS RV32 context switch. MIT License, Copyright (c) 2026 I-SYST inc.
 * Complete machine software interrupt entry, supplied by libTaktOS.
 * MCU vectors branch here with every interrupted register intact.
 * Only the timer calls C. Both entries use the interrupted thread's stack.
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
	.extern g_TaktSoftIntReg
	.extern g_TaktSoftIntClrVal
	.extern g_TaktSwitchSequence
	.extern TaktArchTickHandler
	.extern g_TaktArchTickIrq

#if defined(TAKT_RV32_INTMTX)
#define TICK_ENTRY SYSTIMER_IRQHandler
#else
#define TICK_ENTRY MTIP_IRQHandler
#endif

	/* Keep the CLIC return level in mcause, including on a timer tick. */
	.macro TAKT_TRAP_FRAME
	addi    sp, sp, -FRAME_SIZE
	sw      t0, FRAME_T0(sp)
	csrr    t0, mcause
	sw      t0, FRAME_MCAUSE(sp)
	.endm

	.macro TAKT_SAVE_CALLER
	csrr    t0, mepc
	sw      t0, FRAME_MEPC(sp)
	csrr    t0, mstatus
	sw      t0, FRAME_MSTATUS(sp)
	sw      x1, FRAME_RA(sp)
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
	TAKT_FSAVE
	.endm

	/* Vectored switch. No C prologue, cause dispatch or timer call. */
	.section .iram.text.MSIP_IRQHandler, "ax"
	.global MSIP_IRQHandler
	.type MSIP_IRQHandler, %function
	.balign 64
MSIP_IRQHandler:
	TAKT_TRAP_FRAME
.Lswitch:
	TAKT_SAVE_CALLER
	sw      x3, FRAME_GP(sp)
	sw      x4, FRAME_TP(sp)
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

	/* The target supplies both address and clear value. Publish the
	 * acknowledgement only after the MMIO write, as required by
	 * TaktOSCtxSwitchBlock(). Never read a write-only interrupt register. */
	lw      t0, g_TaktSoftIntReg
	lw      t1, g_TaktSoftIntClrVal
	la      t2, g_TaktSwitchSequence
	sw      t1, 0(t0)
	fence   iorw, iorw
	lw      t1, 0(t2)
	la      t0, g_TaktosCtx
	addi    t1, t1, 1
	sw      t1, 0(t2)

	lw      t1, CTX_CURRENT(t0)
	lw      t2, CTX_NEXT_THREAD(t0)
	sw      sp, TCB_SP(t1)
	lw      sp, TCB_SP(t2)
	sw      t2, CTX_CURRENT(t0)

	lw      x3, FRAME_GP(sp)
	lw      x4, FRAME_TP(sp)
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

.Lreturn:
#if defined(__riscv_flen)
	li      t0, (1 << 13)
	csrs    mstatus, t0
#endif
	TAKT_FRESTORE

	lw      t0, FRAME_MCAUSE(sp)
	lw      t1, FRAME_MEPC(sp)
	lw      t2, FRAME_MSTATUS(sp)
	csrw    mcause, t0
	csrw    mepc, t1
	csrw    mstatus, t2

	lw      x1, FRAME_RA(sp)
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
	lw      t0, FRAME_T0(sp)
	addi    sp, sp, FRAME_SIZE
	mret
	.size MSIP_IRQHandler, . - MSIP_IRQHandler

	/* A tick pends MSIP if necessary and always returns to this frame.
	 * The C ABI preserves s0-s11, gp and tp. Keep the full FP state. */
	.global TICK_ENTRY
	.type TICK_ENTRY, %function
	.balign 4
TICK_ENTRY:
	TAKT_TRAP_FRAME
.Ltick:
	TAKT_SAVE_CALLER
	call    TaktArchTickHandler
	j       .Lreturn
	.size TICK_ENTRY, . - TICK_ENTRY

	/* Compatibility for ports routing both kernel IRQs to a single
	 * entry. Separate vectors bypass this section entirely. */
	.section .iram.text.TaktArchTrapEntry, "ax"
	.global TaktArchTrapEntry
	.type TaktArchTrapEntry, %function
	.balign 4
TaktArchTrapEntry:
	TAKT_TRAP_FRAME
	bgez    t0, .Lignored
	slli    t0, t0, 20
	srli    t0, t0, 20
	addi    t0, t0, -3
	beqz    t0, .Lswitch
	sw      t1, FRAME_T1(sp)
	lw      t1, g_TaktArchTickIrq
	addi    t0, t0, 3
	sub     t0, t0, t1
	lw      t1, FRAME_T1(sp)
	beqz    t0, .Ltick
.Lignored:
	lw      t0, FRAME_T0(sp)
	addi    sp, sp, FRAME_SIZE
	mret
	.size TaktArchTrapEntry, . - TaktArchTrapEntry

	.section .text.TaktOSStartFirst, "ax"
	.global TaktOSStartFirst
	.type   TaktOSStartFirst, %function
	.align  2

TaktOSStartFirst:
	csrci   mstatus, 0x8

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
