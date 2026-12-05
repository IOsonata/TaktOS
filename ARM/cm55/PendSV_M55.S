/*
 * TaktOS Cortex-M55 context switch.
 *
 * Hardware stacks S0-S15, FPSCR and VPR for an active FP/MVE context.
 * Q0-Q7 alias S0-S31. Save only S16-S31 when EXC_RETURN bit 4 is clear;
 * no extra MVE frame or application-specific build option is required.
 * Fresh tasks and the bootstrap use the standard integer exception frame.
 * Both handlers install PSPLIM; the MPU variant also updates region 7.
 * The application owns startup, coprocessor enable and the vector table.
 * TaktOS owns PendSV and SysTick only; first launch does not use SVC.
 *
 * @license
 *
 * MIT License
 *
 * Copyright (c) 2026 I-SYST inc. All rights reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 * ------------------------------------------------------------------------
 */

	.syntax unified
	.thumb

	.arch   armv8.1-m.main
	.arch_extension dsp
#if defined(__ARM_FEATURE_MVE) && (__ARM_FEATURE_MVE != 0)
	.arch_extension mve
#endif
#if (defined(__ARM_FP) && (__ARM_FP != 0)) || (defined(__ARM_FEATURE_MVE) && (__ARM_FEATURE_MVE != 0))
	.fpu    fpv5-sp-d16
#endif

	.extern g_TaktosCtx

#define EXC_RETURN_THREAD_PSP   0xFFFFFFFD
#define EXC_RETURN_FPU_BIT      0x10
#define CONTROL_SPSEL           0x2
#define CTX_CURRENT             0
#define CTX_NEXT_THREAD         4

#define TCB_STACK_BOTTOM        16

#define TAKT_MPU_GUARD_REGION   7

#define TAKT_MPU_RNR_ADDR       0xE000ED98

	.section .text.PendSV_Handler, "ax", %progbits
	.global  PendSV_Handler
	.type    PendSV_Handler, %function
	.thumb_func
	.align   3

PendSV_Handler:

	MRS     r0, PSP

#if (defined(__ARM_FP) && (__ARM_FP != 0)) || (defined(__ARM_FEATURE_MVE) && (__ARM_FEATURE_MVE != 0))
	TST     lr, #EXC_RETURN_FPU_BIT
	IT      EQ
	VSTMDBEQ r0!, {s16-s31}
#endif

	STMDB   r0!, {r4-r11, lr}

	LDR     r1, =g_TaktosCtx

	LDR     r2, [r1, #CTX_CURRENT]
	LDR     r3, [r1, #CTX_NEXT_THREAD]

	STR     r0, [r2, #0]
	LDR     r0, [r3, #0]
	STR     r3, [r1, #CTX_CURRENT]
	LDMIA   r0!, {r4-r11, lr}

#if (defined(__ARM_FP) && (__ARM_FP != 0)) || (defined(__ARM_FEATURE_MVE) && (__ARM_FEATURE_MVE != 0))
	TST     lr, #EXC_RETURN_FPU_BIT
	IT      EQ
	VLDMIAEQ r0!, {s16-s31}
#endif

	MSR     PSP, r0

	LDR     r0, [r3, #TCB_STACK_BOTTOM]
	MSR     PSPLIM, r0

	BX      lr

	.size   PendSV_Handler, . - PendSV_Handler

	.section .text.PendSV_Handler_MPU, "ax", %progbits
	.global  PendSV_Handler_MPU
	.type    PendSV_Handler_MPU, %function
	.thumb_func
	.align   3

PendSV_Handler_MPU:

	MRS     r0, PSP

#if (defined(__ARM_FP) && (__ARM_FP != 0)) || (defined(__ARM_FEATURE_MVE) && (__ARM_FEATURE_MVE != 0))
	TST     lr, #EXC_RETURN_FPU_BIT
	IT      EQ
	VSTMDBEQ r0!, {s16-s31}
#endif

	STMDB   r0!, {r4-r11, lr}

	LDR     r1, =g_TaktosCtx

	LDR     r2, [r1, #CTX_CURRENT]
	LDR     r3, [r1, #CTX_NEXT_THREAD]

	STR     r0, [r2, #0]
	LDR     r0, [r3, #0]
	STR     r3, [r1, #CTX_CURRENT]
	LDMIA   r0!, {r4-r11, lr}

#if (defined(__ARM_FP) && (__ARM_FP != 0)) || (defined(__ARM_FEATURE_MVE) && (__ARM_FEATURE_MVE != 0))
	TST     lr, #EXC_RETURN_FPU_BIT
	IT      EQ
	VLDMIAEQ r0!, {s16-s31}
#endif

	MSR     PSP, r0

	LDR     r0, [r3, #TCB_STACK_BOTTOM]
	MSR     PSPLIM, r0

	LDR     r2, =TAKT_MPU_RNR_ADDR
	MOVS    r1, #TAKT_MPU_GUARD_REGION
	STR     r1, [r2]

	ORR     r1, r0, #0x05
	STR     r1, [r2, #4]
	ORR     r1, r0, #0x01
	STR     r1, [r2, #8]

	BX      lr

	.size   PendSV_Handler_MPU, . - PendSV_Handler_MPU

	.section .text.TaktOSStartFirst, "ax", %progbits
	.global  TaktOSStartFirst
	.type    TaktOSStartFirst, %function
	.thumb_func
	.align   2

TaktOSStartFirst:
	LDR     r1, =g_TaktosCtx
	LDR     r2, =g_TaktBootDiscard
	STR     r2, [r1, #CTX_CURRENT]

	MOVS    r3, #0
	MSR     PSPLIM, r3
	LDR     r0, =g_TaktBootScratchTop
	LDR     r0, [r0]
	MSR     PSP, r0

	MOV     r0, #CONTROL_SPSEL
	MSR     CONTROL, r0
	ISB

	LDR     r0, =0xE000ED04
	LDR     r1, =0x10000000
	STR     r1, [r0]
	DSB
	ISB
	CPSIE   i
1:      B       1b

	.size   TaktOSStartFirst, . - TaktOSStartFirst

	.ltorg
	.end
