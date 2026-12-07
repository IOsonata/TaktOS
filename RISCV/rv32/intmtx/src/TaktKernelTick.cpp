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

/* INTMTX + SYSTIMER architecture. CPU interrupt input 3 is the switch
 * and input 9 is the timer. Startup owns the vector table and clock gates. */
extern "C" const uint32_t g_TaktArchTickIrq = 9u;
extern "C" const uint32_t g_TaktArchIsrMode = TAKT_RISCV_ISR_TEST_MPP;

#define SYSTIMER_CONF          0x000u
#define SYSTIMER_TARGET_CONF   0x034u
#define SYSTIMER_COMP_LOAD     0x050u
#define SYSTIMER_INT_ENA       0x064u
#define SYSTIMER_INT_CLR       0x06cu
#define SYSTIMER_UNIT0_EN      (1u << 30)
#define SYSTIMER_TARGET0_EN    (1u << 24)
#define SYSTIMER_PERIOD_MODE   (1u << 30)
#define SYSTIMER_PERIOD_MAX    ((1u << 26) - 1u)

static volatile uint32_t &Reg(uintptr_t Base, uint32_t Offset)
{
	return *(volatile uint32_t *)(Base + Offset);
}

static bool RouteInterrupt(uint32_t Source, uint32_t Input, uint32_t Priority)
{
	uint32_t mask = 1u << Input;
	uint32_t i;

	if (Source >= g_Rv32IntmtxSourceCount ||
		(Reg(g_Rv32IntCtrlBase, 0u) & mask) != 0u)
	{
		return false;
	}
	// Remove stale ROM mappings to an unused reserved input. Never
	// disturb a route already enabled by a peripheral driver.
	for (i = 0u; i < g_Rv32IntmtxSourceCount; ++i)
	{
		if (i != Source && Reg(g_Rv32IntmtxBase, i * 4u) == Input)
		{
			Reg(g_Rv32IntmtxBase, i * 4u) = g_Rv32IntmtxDisabledInput;
		}
	}
	Reg(g_Rv32IntCtrlBase, 8u) = mask;
	Reg(g_Rv32IntCtrlBase, 8u) = 0u;
	Reg(g_Rv32IntCtrlBase, 4u) &= ~mask; // level-triggered
	Reg(g_Rv32IntCtrlBase, 0x10u + Input * 4u) = Priority;
	Reg(g_Rv32IntmtxBase, Source * 4u) = Input;
	Reg(g_Rv32IntCtrlBase, 0u) |= mask;
	return true;
}

void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz,
	TaktOSTickClockSrc_t TickClockSrc, uint32_t TickPriority)
{
	uint32_t period;
	uint32_t priority;
	uint32_t mask;

	(void)KernClockHz;
	TaktOSDisableInterrupts();
	if (g_TaktSoftIntReg == nullptr || g_Rv32SysTimerBase == 0u ||
		g_Rv32IntmtxBase == 0u || g_Rv32IntCtrlBase == 0u ||
		TickHz == 0u || g_Rv32TimerHz < TickHz ||
		TickClockSrc != TAKTOS_TICK_CLOCK_PROCESSOR)
	{
		TickInitFail();
	}
	period = (uint32_t)(((uint64_t)g_Rv32TimerHz + TickHz / 2u) / TickHz);
	if (period == 0u || period > SYSTIMER_PERIOD_MAX)
	{
		TickInitFail();
	}
	// For cores with a delegation CSR, take these inputs into machine mode.
	// Cores lacking the CSR supply zero; it is never accessed on those cores.
	mask = g_Rv32DelegationMask;
	if (mask != 0u)
	{
		__asm__ volatile ("csrc mideleg, %0" :: "r"(mask) : "memory");
	}
	*g_TaktSoftIntReg = g_TaktSoftIntClrVal;
	if (g_Rv32SoftSource == UINT32_MAX)
	{
		// Native machine software interrupt on the reserved CPU input 3.
		mask = 1u << 3;
		__asm__ volatile ("csrs mie, %0" :: "r"(mask) : "memory");
	}
	else if (!RouteInterrupt(g_Rv32SoftSource, 3u, 1u))
	{
		TickInitFail();
	}
	priority = TickPriority > 31u ? 31u : TickPriority;
	priority = priority == 0u ? 2u : (priority * 15u + 30u) / 31u;

	Reg(g_Rv32SysTimerBase, SYSTIMER_INT_ENA) &= ~1u;
	Reg(g_Rv32SysTimerBase, SYSTIMER_CONF) &= ~SYSTIMER_TARGET0_EN;
	Reg(g_Rv32SysTimerBase, SYSTIMER_CONF) |= SYSTIMER_UNIT0_EN;
	Reg(g_Rv32SysTimerBase, SYSTIMER_TARGET_CONF) = period;
	Reg(g_Rv32SysTimerBase, SYSTIMER_COMP_LOAD) = 1u;
	Reg(g_Rv32SysTimerBase, SYSTIMER_TARGET_CONF) = period | SYSTIMER_PERIOD_MODE;
	Reg(g_Rv32SysTimerBase, SYSTIMER_INT_CLR) = 1u;
	if (!RouteInterrupt(g_Rv32TickSource, g_TaktArchTickIrq, priority))
	{
		TickInitFail();
	}
	if (g_Rv32DelegationMask != 0u)
	{
		mask = 1u << g_TaktArchTickIrq;
		__asm__ volatile ("csrs mie, %0" :: "r"(mask) : "memory");
	}
	Reg(g_Rv32SysTimerBase, SYSTIMER_CONF) |= SYSTIMER_TARGET0_EN;
	Reg(g_Rv32SysTimerBase, SYSTIMER_INT_ENA) |= 1u;
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
}

extern "C" void TaktArchTickHandler(void)
{
	Reg(g_Rv32SysTimerBase, SYSTIMER_INT_CLR) = 1u;
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
	TaktKernelTickHandler();
}
