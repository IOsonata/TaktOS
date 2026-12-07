/*
 * Architectural MTIME/MTIMECMP operations for RV32 CLINT and CLIC.
 * MIT License. Copyright (c) 2026 I-SYST inc.
 */
#ifndef __PORT_RV32_MTIMER_H__
#define __PORT_RV32_MTIMER_H__
#include <stdint.h>
#include "port_rv32_target.h"

static uint64_t s_Deadline;
static uint32_t s_Period;
static uint32_t s_Remainder;
static uint32_t s_Rate;
static uint32_t s_Fraction;

static uint64_t ReadTime(void)
{
	volatile uint32_t *reg = (volatile uint32_t *)g_Rv32MtimeAddr;
	uint32_t hi;
	uint32_t lo;

	do
	{
		hi = reg[1];
		lo = reg[0];
	} while (hi != reg[1]);
	return ((uint64_t)hi << 32) | lo;
}

static void WriteCompare(uint64_t Value)
{
	volatile uint32_t *reg = (volatile uint32_t *)g_Rv32MtimecmpAddr;

	reg[0] = UINT32_MAX;
	reg[1] = (uint32_t)(Value >> 32);
	reg[0] = (uint32_t)Value;
}

static uint32_t NextPeriod(void)
{
	uint32_t period = s_Period;

	if (s_Remainder != 0u)
	{
		if (s_Fraction >= s_Rate - s_Remainder)
		{
			s_Fraction -= s_Rate - s_Remainder;
			++period;
		}
		else
		{
			s_Fraction += s_Remainder;
		}
	}
	return period;
}

static bool MtimerInit(uint32_t TickHz)
{
	if (g_Rv32MtimeAddr == 0u || g_Rv32MtimecmpAddr == 0u ||
		TickHz == 0u || g_Rv32TimerHz < TickHz)
	{
		return false;
	}
	s_Rate = TickHz;
	s_Period = g_Rv32TimerHz / TickHz;
	s_Remainder = g_Rv32TimerHz % TickHz;
	s_Fraction = 0u;
	WriteCompare(UINT64_MAX);
	if (g_Rv32MtimeControlAddr != 0u)
	{
		*(volatile uint32_t *)g_Rv32MtimeControlAddr = g_Rv32MtimeControlValue;
	}
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
	s_Deadline = ReadTime() + NextPeriod();
	WriteCompare(s_Deadline);
	return true;
}

// Filter a spurious MTIP and keep phase for normal periodic ticks. If an
// entire tick was missed (e.g. debugger halt), arm a future compare instead
// of leaving an edge-driven CLIC source continuously asserted.
static bool MtimerTick(void)
{
	uint64_t now = ReadTime();

	if (now < s_Deadline)
	{
		return false;
	}
	s_Deadline += NextPeriod();
	if (s_Deadline <= now)
	{
		s_Deadline = now + s_Period;
	}
	WriteCompare(s_Deadline);
	return true;
}
#endif
