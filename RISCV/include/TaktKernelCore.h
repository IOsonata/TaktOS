/**---------------------------------------------------------------------------
@file   TaktKernelCore.h

@brief  Generic RISC-V kernel core interface for TaktOS

Computes the common thread-stack sizing macros for RISC-V ports and pulls in
TaktOSCriticalSection.h for the interrupt and deferred context-switch
primitives needed by TaktKernel.h.

Arch-level values (frame size, alignment, guard granularity) come from the
arch lib's port header (port_rv32.h, port_rv32f.h, ...).  Selected at compile
time based on the FP ABI advertised by the toolchain.

The HAL is not involved here. TaktOSCriticalSection.h supplies the kernel
interrupt primitives and declares the architecture first-thread launcher.
----------------------------------------------------------------------------*/
#ifndef __TAKTKERNELCORE_H__
#define __TAKTKERNELCORE_H__

/* Arch-level values (frame size, alignment, guard granularity) come from the
 * arch lib's port header.  For RV32, port_rv32.h handles all three ABIs
 * (ilp32 / ilp32f / ilp32d) internally via __riscv_flen.  A future RV64
 * arch lib would add its own conditional include here. */
#include "port_rv32.h"

/* Standard hart-0 CLINT software interrupt. Override through TaktOSInit. */
#define TAKT_RISCV_CLINT_MSIP_ADDR 0x02000000u
#define TAKT_DEFAULT_SOFT_INT_ADDR TAKT_RISCV_CLINT_MSIP_ADDR
#define TAKTOS_SOFT_STACK_CHECK

/* Interrupt handlers execute on the interrupted thread stack. Applications
 * must also reserve their worst-case ISR depth in every thread allocation. */
#ifndef TAKTOS_IDLE_THREAD_STACKSIZE
#define TAKTOS_IDLE_THREAD_STACKSIZE 512u
#endif

#define TAKTOS_THREAD_STACK_LAYOUT_OVERHEAD                        \
    (sizeof(TaktOSThread_t) + sizeof(uint32_t) +                   \
     TAKT_RISCV_THREAD_INIT_FRAME_SIZE +                           \
     TAKT_RISCV_THREAD_INIT_ALIGN_SLACK)

#define TAKTOS_STACK_GUARD_ALIGN       TAKT_RISCV_STACK_GUARD_ALIGN
#define TAKTOS_THREAD_INIT_FRAME_SIZE  TAKT_RISCV_THREAD_INIT_FRAME_SIZE
#define TAKTOS_THREAD_INIT_ALIGN_SLACK TAKT_RISCV_THREAD_INIT_ALIGN_SLACK

#include "TaktOSCriticalSection.h"

#endif /* __TAKTKERNELCORE_H__ */
