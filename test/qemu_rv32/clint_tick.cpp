/* QEMU virt board timer and interrupt adapter.
 * MIT License. Copyright (c) 2026 I-SYST inc.
 */
#include <stddef.h>
#include <stdint.h>
#include "TaktKernel.h"

extern "C" void TaktKernelTickHandler(void);
static uint32_t s_Period;

static uint64_t ReadTime(void)
{
	volatile uint32_t *reg = (volatile uint32_t *)((uintptr_t)g_TaktSoftIntReg + 0xBFF8u);
	uint32_t lo;
	uint32_t hi;
	uint32_t next;

	do
	{
		hi = reg[1];
		lo = reg[0];
		next = reg[1];
	} while (hi != next);
	return ((uint64_t)hi << 32) | lo;
}

static uint64_t ReadCompare(void)
{
	volatile uint32_t *reg = (volatile uint32_t *)((uintptr_t)g_TaktSoftIntReg + 0x4000u);

	return ((uint64_t)reg[1] << 32) | reg[0];
}

static void WriteCompare(uint64_t Value)
{
	volatile uint32_t *reg = (volatile uint32_t *)((uintptr_t)g_TaktSoftIntReg + 0x4000u);

	reg[1] = 0xFFFFFFFFu;
	reg[0] = (uint32_t)Value;
	reg[1] = (uint32_t)(Value >> 32);
}

/* QEMU virt board uses its CLINT timer, independently of IOsonata. */
extern "C" void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz,
	TaktOSTickClockSrc_t TickClockSrc, uint32_t TickPriority)
{
	uint32_t mask = (1u << 3) | (1u << 7);

	(void)TickClockSrc;
	(void)TickPriority;
	TaktOSDisableInterrupts();
	if (g_TaktSoftIntReg == NULL || TickHz == 0u || KernClockHz < TickHz)
	{
		for (;;)
		{
			__asm__ volatile ("wfi");
		}
	}
	s_Period = KernClockHz / TickHz;
	*g_TaktSoftIntReg = g_TaktSoftIntClrVal;
	WriteCompare(ReadTime() + s_Period);
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
	__asm__ volatile ("csrs mie, %0" :: "r"(mask) : "memory");
}

extern "C" int TaktHalTrapDispatch(void)
{
	uint32_t cause;
	uint32_t id;

	__asm__ volatile ("csrr %0, mcause" : "=r"(cause));
	id = cause & 0xFFFu;
	if ((cause & 0x80000000u) == 0u)
	{
		return 0;
	}
	if (id == 7u && s_Period != 0u)
	{
		WriteCompare(ReadCompare() + s_Period);
		TaktKernelTickHandler();
		return 0;
	}
	if (id == 3u)
	{
		*g_TaktSoftIntReg = g_TaktSoftIntClrVal;
		__asm__ volatile ("fence iorw, iorw" ::: "memory");
		++g_TaktSwitchSequence;
		return 1;
	}
	return 0;
}
