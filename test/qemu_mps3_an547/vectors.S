.syntax unified
.thumb
.arch armv8.1-m.main
.arch_extension mve.fp
.section .text.VectorThread, "ax"
.global VectorThread
.type VectorThread, %function
.thumb_func
VectorThread:
 push {r4-r8, lr}
 mov r4, r0
 movw r5, #0x5555
 movw r6, #200
1:
 vdup.32 q0, r4
 vdup.32 q1, r4
 vdup.32 q2, r4
 vdup.32 q3, r4
 vdup.32 q4, r4
 vdup.32 q5, r4
 vdup.32 q6, r4
 vdup.32 q7, r4
 vmsr VPR, r5
 ldr r0, =g_TaktosCtx
 ldr r0, [r0]
 movs r1, #1
 bl TaktOSThreadSleep
 vmov r0, s0
 cmp r0, r4
 bne 2f
 vmov r0, s1
 cmp r0, r4
 bne 2f
 vmov r0, s2
 cmp r0, r4
 bne 2f
 vmov r0, s3
 cmp r0, r4
 bne 2f
 vmov r0, s4
 cmp r0, r4
 bne 2f
 vmov r0, s5
 cmp r0, r4
 bne 2f
 vmov r0, s6
 cmp r0, r4
 bne 2f
 vmov r0, s7
 cmp r0, r4
 bne 2f
 vmov r0, s8
 cmp r0, r4
 bne 2f
 vmov r0, s9
 cmp r0, r4
 bne 2f
 vmov r0, s10
 cmp r0, r4
 bne 2f
 vmov r0, s11
 cmp r0, r4
 bne 2f
 vmov r0, s12
 cmp r0, r4
 bne 2f
 vmov r0, s13
 cmp r0, r4
 bne 2f
 vmov r0, s14
 cmp r0, r4
 bne 2f
 vmov r0, s15
 cmp r0, r4
 bne 2f
 vmov r0, s16
 cmp r0, r4
 bne 2f
 vmov r0, s17
 cmp r0, r4
 bne 2f
 vmov r0, s18
 cmp r0, r4
 bne 2f
 vmov r0, s19
 cmp r0, r4
 bne 2f
 vmov r0, s20
 cmp r0, r4
 bne 2f
 vmov r0, s21
 cmp r0, r4
 bne 2f
 vmov r0, s22
 cmp r0, r4
 bne 2f
 vmov r0, s23
 cmp r0, r4
 bne 2f
 vmov r0, s24
 cmp r0, r4
 bne 2f
 vmov r0, s25
 cmp r0, r4
 bne 2f
 vmov r0, s26
 cmp r0, r4
 bne 2f
 vmov r0, s27
 cmp r0, r4
 bne 2f
 vmov r0, s28
 cmp r0, r4
 bne 2f
 vmov r0, s29
 cmp r0, r4
 bne 2f
 vmov r0, s30
 cmp r0, r4
 bne 2f
 vmov r0, s31
 cmp r0, r4
 bne 2f
 vmrs r0, VPR
 cmp r0, r5
 bne 2f
 subs r6, r6, #1
 bne 1b
 bl TestDone
 pop {r4-r8, pc}
2:
 b TestFail
