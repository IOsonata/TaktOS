/**---------------------------------------------------------------------------
@file   TaktKernelCore.h

@brief  Generic RISC-V kernel core interface for TaktOS

Computes the common thread-stack sizing macros for RISC-V ports and pulls in
TaktOSCriticalSection.h for the interrupt and deferred context-switch
primitives needed by TaktKernel.h.

Arch-level values (frame size, alignment, guard granularity) come from the
arch lib's port header (port_rv32.h, port_rv32f.h, ...).  Selected at compile
time based on the FP ABI advertised by the toolchain.

The HAL is not involved here.  HAL-side glue is supplied through extern
declarations in TaktOSCriticalSection.h (TaktOSCtxSwitch, TaktOSStartFirst).
----------------------------------------------------------------------------*/
#ifndef __TAKTKERNELCORE_H__
#define __TAKTKERNELCORE_H__

/* Arch-level values (frame size, alignment, guard granularity) come from the
 * arch lib's port header.  For RV32, port_rv32.h handles all three ABIs
 * (ilp32 / ilp32f / ilp32d) internally via __riscv_flen.  A future RV64
 * arch lib would add its own conditional include here. */
#include "port_rv32.h"

/* Port-specific default for TaktOSCfg_t.SoftIntAddr.
 * Used by TaktOSInit() when the application leaves the field 0.
 * RV32 default = standard CLINT MSIP base, per the RISC-V Privileged Spec
 * reference (SiFive E series, Nuclei N100/N200/N300, BL616, etc.).  Chips
 * with CLINT at a non-standard base (GD32VF103 at 0xD1000000), with the
 * CLINT registers at another layout (ESP32-C6 - MSIP at 0x20001800, see
 * TaktRiscvClint.h) or no CLINT at all (ESP32-C3 - uses
 * SYSTEM_CPU_INTR_FROM_CPU_0 at 0x600C0014) supply the value explicitly in
 * cfg.SoftIntAddr, or through the chip configuration: TaktRiscvClintConfig()
 * and TaktRiscvClicConfig() store their SoftIntAddr here, so an application
 * on such a chip can leave cfg.SoftIntAddr 0 as well. */
#define TAKT_RISCV_CLINT_MSIP_ADDR     0x02000000u

#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
extern uintptr_t g_TaktSoftIntAddrDefault;
#ifdef __cplusplus
}
#endif
#define TAKT_DEFAULT_SOFT_INT_ADDR     g_TaktSoftIntAddrDefault

#define TAKTOS_THREAD_STACK_LAYOUT_OVERHEAD                        \
    (sizeof(TaktOSThread_t) + sizeof(uint32_t) +                   \
     TAKT_RISCV_THREAD_INIT_FRAME_SIZE +                           \
     TAKT_RISCV_THREAD_INIT_ALIGN_SLACK)

#define TAKTOS_STACK_GUARD_ALIGN       TAKT_RISCV_STACK_GUARD_ALIGN
#define TAKTOS_THREAD_INIT_FRAME_SIZE  TAKT_RISCV_THREAD_INIT_FRAME_SIZE
#define TAKTOS_THREAD_INIT_ALIGN_SLACK TAKT_RISCV_THREAD_INIT_ALIGN_SLACK

/* Idle-thread usable payload above the reserved frame/guard overhead.
 *
 * This port has no interrupt stack.  A trap builds its frame on the stack of
 * the interrupted thread and TaktHalTrapDispatch, the tick handler and every
 * chip interrupt handler then run below that frame, on the same stack.  This
 * holds for the idle thread too.  The kernel tick path alone needs 64 bytes
 * below the frame (rv32imac, -Os), so the 16 bytes of the Cortex-M ports let
 * the first tick taken in the idle thread write over the idle TCB.
 *
 * 256 covers the kernel paths and a plain driver handler.  A target with
 * deeper interrupt handlers builds the library with a larger value. */
#ifndef TAKTOS_IDLE_THREAD_STACKSIZE
#define TAKTOS_IDLE_THREAD_STACKSIZE   256u
#endif

#include "TaktOSCriticalSection.h"

#endif /* __TAKTKERNELCORE_H__ */
