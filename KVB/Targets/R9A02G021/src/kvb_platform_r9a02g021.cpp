/**-------------------------------------------------------------------------
 * @file    kvb_platform_r9a02g021.cpp
 *
 * @brief   KVB platform overrides for the FPB-R9A02G021.
 *
 * Provides:
 *
 *   - board and CPU identification strings used in KVB run reports
 *   - interrupt probe on CLIC input 50 (IELSR31), a spare input.  It is
 *     made pending through clicintip.  The vector entry below replaces the
 *     weak one of the IOsonata Vectors_R9A02.c.
 *   - kvb_taktos_platform_cfg(): CLIC setup of the TaktOS RV32 library
 *
 * Cycle count and time come from ports/platforms/riscv.
 * -------------------------------------------------------------------------*/
#include <stddef.h>
#include <stdint.h>

#include "r9a02g021.h"
#include "kvb_platform_port.h"
#include "kvb_config.h"

#include "TaktOS.h"
#include "TaktRiscvConfig.h"
#include "core_timer.h"
#include "system_r9a02.h"
#include "riscv_irq.h"

#define KVB_R9A02G021_PROBE_ID   (R9A02_CLIC_ID_IELSR0 + 31u)

extern "C" KvbStatus kvb_platform_riscv_clic_probe_init(uintptr_t ctrl_base, uint32_t id, uint8_t ctl,
                                                        KvbPlatformIrqHandler handler, void *arg);
extern "C" KvbStatus kvb_platform_riscv_clic_probe_trigger(void);
extern "C" KvbStatus kvb_platform_riscv_clic_probe_disable(void);
extern "C" void kvb_platform_riscv_clic_probe_handler(void);

alignas(16) static uint8_t s_IrqStack[1024];
static TaktRiscvCfg_t s_ArchCfg;

/* Called by the TaktOS port before TaktOSInit() */
extern "C" void kvb_taktos_platform_cfg(TaktOSCfg_t *cfg)
{
	RiscvCoreTimerInfo_t timer;

	cfg->KernClockHz = 0u;
	if (!RiscvCoreTimerInit(&timer))
	{
		return;
	}
	s_ArchCfg.MtimeAddr = timer.CounterAddr;
	s_ArchCfg.MtimecmpAddr = timer.CompareAddr;
	s_ArchCfg.ClicBase = timer.ClicBase;
	s_ArchCfg.MtimeHz = timer.ClockHz;
	s_ArchCfg.SoftIntTrigVal = timer.SoftIntTrigVal;
	s_ArchCfg.SoftIntClrVal = timer.SoftIntClrVal;
	s_ArchCfg.SoftIntId = timer.SoftIntId;
	s_ArchCfg.TimerIntId = timer.TimerIntId;
	s_ArchCfg.SoftIntCtl = 0x1Fu;
	s_ArchCfg.TimerIntCtl = 0x8Fu;
	s_ArchCfg.pIrqStack = s_IrqStack;
	s_ArchCfg.IrqStackSize = sizeof(s_IrqStack);
	cfg->KernClockHz = timer.ClockHz;
	cfg->SoftIntAddr = timer.SoftIntAddr;
	cfg->pArchCfg = &s_ArchCfg;
}

/* Hardware vectored entry of the probe input */
extern "C" __attribute__((naked, used)) void IELSR31_IRQHandler(void)
{
	__asm__ volatile (
		RISCV_IRQ_SAVE
		"call kvb_platform_riscv_clic_probe_handler\n"
		RISCV_IRQ_RESTORE
	);
}

extern "C" KvbStatus kvb_platform_irq_probe_init(KvbPlatformIrqHandler handler, void *arg)
{
    return kvb_platform_riscv_clic_probe_init(R9A02_CLIC_CTRL_BASE, KVB_R9A02G021_PROBE_ID,
                                              KVB_R9A02G021_PROBE_CTL, handler, arg);
}

extern "C" KvbStatus kvb_platform_irq_probe_trigger(void)
{
    return kvb_platform_riscv_clic_probe_trigger();
}

extern "C" KvbStatus kvb_platform_irq_probe_disable(void)
{
    return kvb_platform_riscv_clic_probe_disable();
}

extern "C" const char *kvb_platform_irq_probe_name(void)
{
    return "CLIC IELSR31";
}

extern "C" const char *kvb_platform_board_name(void)
{
    return "FPB-R9A02G021";
}

extern "C" const char *kvb_platform_cpu_name(void)
{
    return "RV32IMAC Zba Zbb Zbs @ 48 MHz (R9A02G021)";
}
