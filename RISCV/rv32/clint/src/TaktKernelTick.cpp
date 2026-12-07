/*
 * RV32 architecture scheduler tick. Target data is required at link time.
 * MIT License. Copyright (c) 2026 I-SYST inc.
 */
#include <stdint.h>
#include "TaktKernel.h"
#include "port_rv32_target.h"

extern "C" void TaktKernelTickHandler(void);
static void TickInitFail(void) __attribute__((noreturn));

static void TickInitFail(void)
{
	TaktOSDisableInterrupts();
	for (;;)
	{
		__asm__ volatile ("wfi");
	}
}

#include "port_rv32_mtimer.h"

extern "C" const uint32_t g_TaktArchTickIrq = 7u;
extern "C" const uint32_t g_TaktArchIsrMode = TAKT_RISCV_ISR_TEST_MPP;

void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz,
	TaktOSTickClockSrc_t TickClockSrc, uint32_t TickPriority)
{
	uint32_t mask = (1u << 3) | (1u << 7);

	(void)KernClockHz;
	(void)TickPriority; // Standard machine interrupts have fixed priorities.
	TaktOSDisableInterrupts();
	if (g_TaktSoftIntReg == nullptr || TickClockSrc != TAKTOS_TICK_CLOCK_PROCESSOR)
	{
		TickInitFail();
	}
	__asm__ volatile ("csrc mie, %0" :: "r"(mask) : "memory");
	*g_TaktSoftIntReg = g_TaktSoftIntClrVal;
	if (!MtimerInit(TickHz))
	{
		TickInitFail();
	}
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
	__asm__ volatile ("csrs mie, %0" :: "r"(mask) : "memory");
}

extern "C" void TaktArchTickHandler(void)
{
	if (MtimerTick())
	{
		TaktKernelTickHandler();
	}
}
