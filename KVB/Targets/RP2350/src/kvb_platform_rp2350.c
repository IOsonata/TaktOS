/* RP235x Hazard3 identification and IRQ probe, independent of the kernel.
 * The probe reserves TIMER0 alarm 0 through the normal IOsonata timer API.
 * Its counter is stopped at the driver level; INTF forces each single-shot
 * callback without waiting for a deadline. The scheduler uses SIO MTIME.
 */
#include <stddef.h>
#include "coredev/timer.h"
#include "rp2.h"
#include "hardware/regs/timer.h"
#include "kvb_platform_port.h"

#ifndef PICO_RP2350A
#error "Select the RP235xA or RP235xB package to match the IOsonata library"
#elif PICO_RP2350A
#define KVB_RP_BOARD "Raspberry Pi Pico 2"
#define KVB_RP_PACKAGE "RP235xA"
#else
#define KVB_RP_BOARD "RP235xB"
#define KVB_RP_PACKAGE "RP235xB"
#endif

static TimerDev_t s_ProbeTimer;
static KvbPlatformIrqHandler s_ProbeHandler;
static void *s_ProbeArg;
static bool s_ProbeReady;
static const TimerCfg_t s_ProbeCfg = {
	.DevNo = 0,
	.ClkSrc = TIMER_CLKSRC_DEFAULT,
	.Freq = 1000000U,
	.IntPrio = 1,
};

static void ProbeIrq(TimerDev_t *timer, int trigger, void *arg)
{
	(void)timer;
	(void)trigger;
	(void)arg;
	if (s_ProbeHandler != NULL)
	{
		s_ProbeHandler(s_ProbeArg);
	}
}

KvbStatus kvb_platform_irq_probe_init(KvbPlatformIrqHandler handler, void *arg)
{
	if (handler == NULL)
	{
		return KVB_ERR_INVALID_ARG;
	}
	if (s_ProbeReady)
	{
		(void)kvb_platform_irq_probe_disable();
	}
	if (!TimerInit(&s_ProbeTimer, &s_ProbeCfg))
	{
		return KVB_ERR_UNSUPPORTED;
	}
	TimerDisable(&s_ProbeTimer);
	s_ProbeHandler = handler;
	s_ProbeArg = arg;
	s_ProbeReady = true;
	return KVB_OK;
}

KvbStatus kvb_platform_irq_probe_trigger(void)
{
	if (!s_ProbeReady)
	{
		return KVB_ERR_UNSUPPORTED;
	}
	// Configure the callback with the timer disabled: no alarm is armed.
	if (nsTimerEnableTrigger(&s_ProbeTimer, 0, 1000000000ULL,
		TIMER_TRIG_TYPE_SINGLE, ProbeIrq, NULL) == 0U)
	{
		return KVB_ERR_UNSUPPORTED;
	}
	RP_SET(TIMER0_BASE, TIMER_INTF_OFFSET) = 1U;
	__asm volatile ("fence iorw, iorw" ::: "memory");
	return KVB_OK;
}

KvbStatus kvb_platform_irq_probe_disable(void)
{
	if (!s_ProbeReady)
	{
		return KVB_ERR_UNSUPPORTED;
	}
	TimerDisableTrigger(&s_ProbeTimer, 0);
	(void)TimerPowerOff(&s_ProbeTimer);
	s_ProbeReady = false;
	s_ProbeHandler = NULL;
	s_ProbeArg = NULL;
	return KVB_OK;
}

const char *kvb_platform_irq_probe_name(void)
{
	return "TIMER0 alarm 0 INTF through IOsonata";
}

const char *kvb_platform_board_name(void)
{
	return KVB_RP_BOARD;
}

const char *kvb_platform_cpu_name(void)
{
	return "Hazard3 RV32IMAC @ 150 MHz (" KVB_RP_PACKAGE " core 0)";
}

const char *kvb_platform_timing_source(void)
{
	return "mcycle";
}
