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
extern "C" const uint32_t g_TaktArchIsrMode = TAKT_RISCV_ISR_TEST_MIL;

static volatile uint8_t *ClicSlot(unsigned int Id)
{
	return (volatile uint8_t *)(g_Rv32ClicBase + 0x1000u + Id * 4u);
}

static uint8_t ClicLevel(uint32_t Level, uint32_t Bits)
{
	uint32_t shift = 8u - Bits;

	return (uint8_t)((Level << shift) | ((1u << shift) - 1u));
}

static void ClicConfigure(unsigned int Id, unsigned int Level, unsigned int Bits)
{
	volatile uint8_t *slot = ClicSlot(Id);

	slot[1] = 0u;
	slot[2] |= 1u; // SHV; preserve target interrupt mode and trigger type.
	slot[3] = ClicLevel(Level, Bits);
	slot[0] = 0u;
}

void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz,
	TaktOSTickClockSrc_t TickClockSrc, uint32_t TickPriority)
{
	uint32_t bits;
	uint32_t maxlevel;
	uint32_t priority;

	(void)KernClockHz;
	TaktOSDisableInterrupts();
	if (g_TaktSoftIntReg == nullptr || g_Rv32ClicBase == 0u ||
		TickClockSrc != TAKTOS_TICK_CLOCK_PROCESSOR)
	{
		TickInitFail();
	}
	if (ClicSlot(3u)[1] != 0u || ClicSlot(7u)[1] != 0u)
	{
		TickInitFail();
	}
	bits = (*(volatile uint8_t *)g_Rv32ClicBase >> 1u) & 15u;
	if (bits < 2u || bits > 8u)
	{
		TickInitFail();
	}
	maxlevel = (1u << bits) - 1u;
	priority = TickPriority == 0u ? 1u : TickPriority;
	if (priority > 31u)
	{
		priority = 31u;
	}
	// Low level 1 is reserved for the deferred switch; all kernel-aware
	// peripheral ISRs must be above it.
	ClicConfigure(3u, 1u, bits);
	ClicConfigure(7u, 2u + (priority - 1u) * (maxlevel - 2u) / 30u, bits);
	*g_TaktSoftIntReg = g_TaktSoftIntClrVal;
	if (!MtimerInit(TickHz))
	{
		TickInitFail();
	}
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
	ClicSlot(3u)[1] = 1u;
	ClicSlot(7u)[1] = 1u;
}

extern "C" void TaktArchTickHandler(void)
{
	if (MtimerTick())
	{
		TaktKernelTickHandler();
	}
}
