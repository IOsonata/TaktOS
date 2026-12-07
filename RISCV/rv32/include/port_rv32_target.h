/*
 * Required RV32 target data. Supply the symbols for the selected architecture
 * library from target startup/clock code. No HAL headers or HAL calls.
 * MIT License. Copyright (c) 2026 I-SYST inc.
 */
#ifndef __PORT_RV32_TARGET_H__
#define __PORT_RV32_TARGET_H__
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

// All architecture libraries.
extern const uintptr_t g_Rv32SoftIntAddr;
extern const uint32_t g_Rv32SoftIntSetValue;
extern const uint32_t g_Rv32SoftIntClearValue;
extern uint32_t g_Rv32TimerHz;

// CLINT and CLIC: two 64-bit registers, each accessed as two RV32 words.
extern const uintptr_t g_Rv32MtimeAddr;
extern const uintptr_t g_Rv32MtimecmpAddr;
// Zero control address for an always-running MTIMER.
extern const uintptr_t g_Rv32MtimeControlAddr;
extern const uint32_t g_Rv32MtimeControlValue;

// CLIC: base of cliccfg, followed by per-interrupt slots at +0x1000.
extern const uintptr_t g_Rv32ClicBase;

// INTMTX: source-map base and CPU interrupt enable register base.
extern const uintptr_t g_Rv32IntmtxBase;
extern const uintptr_t g_Rv32IntCtrlBase;
extern const uint32_t g_Rv32IntmtxSourceCount;
extern const uint32_t g_Rv32IntmtxDisabledInput;
extern const uint32_t g_Rv32TickSource;
// UINT32_MAX denotes a native machine software interrupt (CPU input 3).
extern const uint32_t g_Rv32SoftSource;
extern const uintptr_t g_Rv32SysTimerBase;
// Nonzero on implementations providing a delegation CSR for CPU interrupts.
extern const uint32_t g_Rv32DelegationMask;

#ifdef __cplusplus
}
#endif
#endif
