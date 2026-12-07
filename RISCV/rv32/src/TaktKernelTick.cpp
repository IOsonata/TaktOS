/*
 * Generic RV32 scheduler tick using the IOsonata Timer interface.
 * MIT License. Copyright (c) 2026 I-SYST inc.
 */
#include <stddef.h>
#include <stdint.h>
#include "TaktKernel.h"
#include "coredev/timer.h"

extern "C" void TaktKernelTickHandler(void);
/* MCU HAL configures the software interrupt and returns the timer's
 * hardware interrupt priority (negative on unsupported configuration). */
extern "C" int TaktRiscvIrqInit(uint32_t TickPriority);

static TimerDev_t s_TickTimer;

static void TickHandler(TimerDev_t * const pTimer, int TrigNo, void * const pContext)
{
	(void)pTimer;
	(void)TrigNo;
	(void)pContext;
	TaktKernelTickHandler();
}

static void TickInitFail(void) __attribute__((noreturn));

static void TickInitFail(void)
{
	TaktOSDisableInterrupts();
	for (;;)
	{
		__asm__ volatile ("wfi");
	}
}

void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz,
	TaktOSTickClockSrc_t TickClockSrc, uint32_t TickPriority)
{
	TimerCfg_t cfg = {};
	uint64_t period;
	uint64_t actual;
	uint64_t error;

	(void)KernClockHz; // TimerInit obtains the clock from the HAL.
	TaktOSDisableInterrupts();
	if (TickHz == 0u || TickHz > 1000000000u ||
		TickClockSrc != TAKTOS_TICK_CLOCK_PROCESSOR)
	{
		TickInitFail();
	}
	cfg.IntPrio = TaktRiscvIrqInit(TickPriority);
	cfg.DevNo = TimerGetHighFreqDevNo();
	cfg.ClkSrc = TIMER_CLKSRC_DEFAULT;
	cfg.Freq = TickHz <= UINT32_MAX / 1000u ? TickHz * 1000u : 0u;
	if (cfg.IntPrio < 0 || cfg.DevNo < 0 || !TimerInit(&s_TickTimer, &cfg))
	{
		TickInitFail();
	}
	// Some drivers enable global interrupts during Init. The first task's
	// mret enables delivery; the periodic trigger is still disarmed.
	TaktOSDisableInterrupts();
	period = (1000000000ULL + TickHz / 2u) / TickHz;
	actual = nsTimerEnableTrigger(&s_TickTimer, 0, period,
		TIMER_TRIG_TYPE_CONTINUOUS, TickHandler, NULL);
	error = actual > period ? actual - period : period - actual;
	if (actual == 0u || s_TickTimer.Freq == 0u ||
		error > (1000000000ULL + s_TickTimer.Freq - 1u) / s_TickTimer.Freq)
	{
		TimerPowerOff(&s_TickTimer);
		TickInitFail();
	}
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
}
