/*
 * TaktOS RV32 runtime configuration.
 * MIT License. Copyright (c) 2026 I-SYST inc.
 */
#ifndef __TAKTRISCVCONFIG_H__
#define __TAKTRISCVCONFIG_H__

#include <stdint.h>

/* Supply through TaktOSCfg_t.pArchCfg. TaktOSInit copies this data.
 * The MCU startup owns mtvec, mtvt, clock gates and interrupt routing.
 * Its software and timer vectors enter MSIP_IRQHandler / MTIP_IRQHandler
 * directly, with all registers intact. Both handlers belong to libTaktOS.
 *
 * IRQ entries share the mscratch convention: IRQ stack top in thread
 * context, zero while an ISR uses that stack. Nested entries stay on it.
 * pIrqStack is required caller-owned static storage, 16-byte aligned.
 * Size it for the deepest nested ISR chain. It must remain allocated for
 * the kernel lifetime. TaktOSInit rejects a missing or misaligned stack.
 */
typedef struct __TaktRiscvCfg {
	uintptr_t MtimeAddr;
	uintptr_t MtimecmpAddr;
	uintptr_t ClicBase;       /* 0: CLINT, otherwise CLIC register base. */
	uint32_t MtimeHz;         /* 0: TaktOSCfg_t.KernClockHz. */
	uint32_t SoftIntTrigVal;
	uint32_t SoftIntClrVal;
	uint16_t SoftIntId;       /* 0: machine software interrupt, ID 3. */
	uint16_t TimerIntId;      /* 0: machine timer interrupt, ID 7. */
	uint8_t SoftIntCtl;       /* CLIC: lowest nonzero interrupt level. */
	uint8_t TimerIntCtl;      /* CLIC: level above software interrupt. */
	void *pIrqStack;
	uint32_t IrqStackSize;
} TaktRiscvCfg_t;

/* RV32 requires pArchCfg. Chip timer clocks must already be running before
 * TaktOSStart(). SoftIntAddr remains in TaktOSCfg_t; zero selects the standard
 * hart-0 CLINT MSIP address. This library never installs a vector table.
 */

#endif
