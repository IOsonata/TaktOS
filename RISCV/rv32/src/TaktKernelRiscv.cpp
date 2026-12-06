/*
 * TaktOS RV32 context and weak standard CLINT scheduler tick.
 * MIT License. Copyright (c) 2026 I-SYST inc.
 * Startup, vectors, clocks and peripheral routing belong to the HAL/application.
 */
#include <stddef.h>
#include <stdint.h>
#include "TaktKernel.h"
#include "TaktOSThread.h"
#include "port_rv32.h"

extern "C" void TaktOSThreadExit(void);
extern "C" void TaktKernelTickHandler(void);
extern "C" int TaktHalTrapDispatch(void);
extern "C" {
uint32_t g_TaktSoftIntTrigVal = 1u;
uint32_t g_TaktSoftIntClrVal = 0u;
uint32_t g_TaktRiscvIsrTest = TAKT_RISCV_ISR_TEST_NONE;
volatile uint32_t g_TaktSwitchSequence;
}

static uint32_t s_Period;

static_assert(offsetof(TaktOSThread_t, pSp) == TCB_SP, "TCB stack offset");
static_assert((FRAME_SIZE & 15u) == 0u, "RV32 frame alignment");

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

extern "C" void *TaktKernelStackInit(void *pStackTop, void (*pThreadFct)(void *), void *pArg)
{
	uintptr_t sp = ((uintptr_t)pStackTop & ~(uintptr_t)15u) - FRAME_SIZE;
	uint32_t *frame = (uint32_t *)sp;
	uint32_t gp;
	uint32_t tp;
	uint32_t i;

	for (i = 0u; i < FRAME_SIZE / 4u; ++i)
	{
		frame[i] = 0u;
	}
	__asm__ volatile ("mv %0, gp" : "=r"(gp));
	__asm__ volatile ("mv %0, tp" : "=r"(tp));
	frame[FRAME_MEPC / 4u] = (uint32_t)pThreadFct;
	frame[FRAME_MSTATUS / 4u] = MSTATUS_TASK_INIT;
	/* CLIC: MPP=M, MPIE=1, MPIL=0. Standard mcause ignores these bits. */
	frame[FRAME_MCAUSE / 4u] = (3u << 28) | (1u << 27);
	frame[FRAME_RA / 4u] = (uint32_t)TaktOSThreadExit;
	frame[FRAME_A0 / 4u] = (uint32_t)pArg;
	frame[FRAME_GP / 4u] = gp;
	frame[FRAME_TP / 4u] = tp;
	return (void *)sp;
}

/* Standard hart-0 CLINT default. Other timer layouts use an application
 * definition of this existing hook, for example IOsonata's Timer interface. */
extern "C" __attribute__((weak)) void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz,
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

extern "C" __attribute__((weak)) int TaktHalTrapDispatch(void)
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
