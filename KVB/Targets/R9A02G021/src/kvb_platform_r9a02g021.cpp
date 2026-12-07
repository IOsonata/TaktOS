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
#include "TaktKernel.h"
#include "TaktKernelTick.h"
#include "coredev/timer.h"
#include "system_r9a02.h"
#include "interrupt_r9a02.h"
#include "clic.h"
#include "coredev/system_core_clock.h"

#define KVB_R9A02G021_PROBE_ID   (R9A02_CLIC_ID_IELSR0 + 31u)

extern "C" KvbStatus kvb_platform_riscv_clic_probe_init(uintptr_t ctrl_base, uint32_t id, uint8_t ctl,
                                                        KvbPlatformIrqHandler handler, void *arg);
extern "C" KvbStatus kvb_platform_riscv_clic_probe_trigger(void);
extern "C" KvbStatus kvb_platform_riscv_clic_probe_disable(void);
extern "C" void kvb_platform_riscv_clic_probe_handler(void);

static TimerDev_t s_TickTimer;

/* Application integration uses the existing port functions and Timer API. */
extern "C" void kvb_taktos_platform_cfg(TaktOSCfg_t *cfg)
{
	cfg->KernClockHz = SystemCoreClockGet();
	cfg->SoftIntAddr = (uintptr_t)&R9A02_IMT->MSIP;
}

extern "C" bool TaktKernelHandlerAssign(uintptr_t HandlerBaseAddr)
{
	(void)HandlerBaseAddr;
	g_TaktSoftIntTrigVal = 0u;
	g_TaktSoftIntClrVal = 1u;
	g_TaktRiscvIsrTest = TAKT_RISCV_ISR_TEST_MIL;
	return false;
}

static void kvb_tick_isr(TimerDev_t *pTimer, int TrigNo, void *pContext)
{
	(void)pTimer;
	(void)TrigNo;
	(void)pContext;
	TaktKernelTickHandler();
}

extern "C" void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz,
	TaktOSTickClockSrc_t TickClockSrc, uint32_t TickPriority)
{
	TimerCfg_t cfg = {};
	uint32_t priority = TickPriority != 0u ? TickPriority : 1u;
	uint64_t period;
	uint64_t actual;
	uint64_t error;
	bool ready;

	(void)KernClockHz;
	(void)TickClockSrc;
	TaktOSDisableInterrupts();
	CLIC_INT_IE_REG(R9A02_CLIC_CTRL_BASE, R9A02_CLIC_ID_MSIP) = 0u;
	*g_TaktSoftIntReg = g_TaktSoftIntClrVal;
	if (TickHz == 0u)
	{
		for (;;)
		{
			__asm__ volatile ("wfi");
		}
	}
	if (priority > 31u)
	{
		priority = 31u;
	}
	cfg.DevNo = TimerGetHighFreqDevNo();
	cfg.ClkSrc = TIMER_CLKSRC_DEFAULT;
	/* 1000 counter ticks per scheduler tick, rounded by the Timer driver. */
	cfg.Freq = TickHz <= UINT32_MAX / 1000u ? TickHz * 1000u : 0u;
	cfg.IntPrio = (int)(2u + (priority - 1u) * 13u / 30u);
	period = (1000000000ULL + TickHz / 2u) / TickHz;
	ready = TimerInit(&s_TickTimer, &cfg);
	/* Some HAL timers enable global delivery during Init. The trigger is
	 * still disarmed; hold interrupts until the first task's mret. */
	TaktOSDisableInterrupts();
	if (ready)
	{
		actual = nsTimerEnableTrigger(&s_TickTimer, 0, period,
			TIMER_TRIG_TYPE_CONTINUOUS, kvb_tick_isr, NULL);
		error = actual > period ? actual - period : period - actual;
		ready = actual != 0u && s_TickTimer.Freq != 0u &&
			error <= (1000000000ULL + s_TickTimer.Freq - 1u) / s_TickTimer.Freq;
	}
	if (!ready)
	{
		/* Do not run a scheduler with a missing or out-of-range tick. */
		for (;;)
		{
			__asm__ volatile ("wfi");
		}
	}
	/* Level 1 is reserved for the deferred context switch. */
	ClicEnableSlotRaw(R9A02_CLIC_CTRL_BASE, R9A02_CLIC_ID_MSIP,
		CLIC_INT_ATTR_SHV_Msk, ClicCtlFromLevel(1u, R9A02_CLIC_NLBITS));
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
}

/* Hardware vectored entry of the probe input */
extern "C" __attribute__((interrupt("machine"), used)) void IELSR31_IRQHandler(void)
{
	kvb_platform_riscv_clic_probe_handler();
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
