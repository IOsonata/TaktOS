/*
 * TaktOS RV32 machine timer, software interrupt and initial context.
 * MIT License. Copyright (c) 2026 I-SYST inc.
 * One architecture library supports CLINT and CLIC using runtime data.
 * MCU startup owns vector tables, clock control and peripheral routing.
 */
#include <stddef.h>
#include <stdint.h>
#include "TaktKernel.h"
#include "TaktOSThread.h"
#include "TaktRiscvConfig.h"
#include "port_rv32.h"

#define TAKT_CLIC_INTIP 0x1000u
#define TAKT_CLIC_INTIE 0x1001u
#define TAKT_CLIC_INTATTR 0x1002u
#define TAKT_CLIC_INTCTL 0x1003u

extern "C" void TaktOSThreadExit(void);
extern "C" void TaktKernelTickHandler(void);
extern "C" int TaktArchTrapDispatch(void);
extern "C" {
uint32_t g_TaktSoftIntTrigVal = 1u;
volatile uint32_t g_TaktSwitchSequence;
uintptr_t g_TaktIrqStackTop;
}

static TaktRiscvCfg_t s_Cfg;
static uint32_t s_Period;
static uint32_t s_MieMask;

static_assert(offsetof(TaktOSThread_t, pSp) == TCB_SP, "TCB stack offset");
static_assert((FRAME_SIZE & 15u) == 0u, "RV32 frame alignment");

static volatile uint8_t *ClicReg(uint32_t Offset, uint32_t Id)
{
	return (volatile uint8_t *)(s_Cfg.ClicBase + Offset + 4u * Id);
}

static uint64_t ReadTime(void)
{
	volatile uint32_t *reg = (volatile uint32_t *)s_Cfg.MtimeAddr;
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
	volatile uint32_t *reg = (volatile uint32_t *)s_Cfg.MtimecmpAddr;
	return ((uint64_t)reg[1] << 32) | reg[0];
}

static void WriteCompare(uint64_t Value)
{
	volatile uint32_t *reg = (volatile uint32_t *)s_Cfg.MtimecmpAddr;

	reg[1] = 0xFFFFFFFFu;
	reg[0] = (uint32_t)Value;
	reg[1] = (uint32_t)(Value >> 32);
}

extern "C" bool TaktKernelConfigure(const TaktOSCfg_t *Cfg)
{
	TaktRiscvCfg_t cfg = {};
	uintptr_t soft = Cfg->SoftIntAddr != 0u ? Cfg->SoftIntAddr : TAKT_DEFAULT_SOFT_INT_ADDR;
	uintptr_t stack;
	uint32_t tick = Cfg->TickHz != 0u ? Cfg->TickHz : TAKTOS_DEFAULT_TICK_HZ;
	uint32_t clock;
	uint32_t saved;
	uintptr_t vector;

	if (Cfg->pArchCfg == NULL)
	{
		return false;
	}
	cfg = *(const TaktRiscvCfg_t *)Cfg->pArchCfg;
	cfg.SoftIntId = cfg.SoftIntId != 0u ? cfg.SoftIntId : 3u;
	cfg.TimerIntId = cfg.TimerIntId != 0u ? cfg.TimerIntId : 7u;
	clock = cfg.MtimeHz != 0u ? cfg.MtimeHz : Cfg->KernClockHz;
	stack = (uintptr_t)cfg.pIrqStack;
	__asm__ volatile ("csrr %0, mtvec" : "=r"(vector));
	if (Cfg->HandlerBaseAddr != 0u || vector == 0u || clock < tick ||
		cfg.MtimeAddr == 0u || cfg.MtimecmpAddr == 0u ||
		((cfg.MtimeAddr | cfg.MtimecmpAddr | soft) & 3u) != 0u ||
		cfg.SoftIntId == cfg.TimerIntId || cfg.SoftIntTrigVal == cfg.SoftIntClrVal)
	{
		return false;
	}
	if (stack == 0u || ((stack | cfg.IrqStackSize) & 15u) != 0u ||
		cfg.IrqStackSize < 256u || stack + cfg.IrqStackSize < stack)
	{
		return false;
	}
	if (cfg.ClicBase == 0u)
	{
		if (cfg.SoftIntId >= 32u || cfg.TimerIntId >= 32u)
		{
			return false;
		}
	}
	else if ((cfg.ClicBase & 3u) != 0u || cfg.SoftIntId >= 4096u ||
		cfg.TimerIntId >= 4096u || cfg.SoftIntCtl == 0u ||
		cfg.TimerIntCtl <= cfg.SoftIntCtl || (vector & 3u) != 3u)
	{
		return false;
	}

	saved = TaktOSEnterCritical();
	s_Cfg = cfg;
	s_Period = clock / tick;
	s_MieMask = 0u;
	if (cfg.ClicBase != 0u)
	{
		*ClicReg(TAKT_CLIC_INTIE, cfg.SoftIntId) = 0u;
		*ClicReg(TAKT_CLIC_INTIE, cfg.TimerIntId) = 0u;
	}
	else
	{
		s_MieMask = (1u << cfg.SoftIntId) | (1u << cfg.TimerIntId);
		__asm__ volatile ("csrc mie, %0" :: "r"(s_MieMask) : "memory");
	}
	g_TaktSoftIntTrigVal = cfg.SoftIntTrigVal;
	g_TaktSwitchSequence = 0u;
	g_TaktIrqStackTop = stack + cfg.IrqStackSize;
	__asm__ volatile ("csrw mscratch, %0" :: "r"(g_TaktIrqStackTop) : "memory");
	TaktOSExitCritical(saved);
	return true;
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

static void EnableClic(uint32_t Id, uint8_t Control)
{
	*ClicReg(TAKT_CLIC_INTATTR, Id) = 0xC3u; /* Machine mode, hardware vectored, rising edge. */
	*ClicReg(TAKT_CLIC_INTCTL, Id) = Control;
	*ClicReg(TAKT_CLIC_INTIP, Id) = 0u;
	*ClicReg(TAKT_CLIC_INTIE, Id) = 1u;
}

extern "C" void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz,
	TaktOSTickClockSrc_t TickClockSrc, uint32_t TickPriority)
{
	(void)KernClockHz;
	(void)TickHz;
	(void)TickClockSrc;
	(void)TickPriority;

	/* Leave global interrupts masked until the first task's mret. */
	TaktOSDisableInterrupts();
	*g_TaktSoftIntReg = s_Cfg.SoftIntClrVal;
	WriteCompare(ReadTime() + s_Period);
	if (s_Cfg.ClicBase != 0u)
	{
		EnableClic(s_Cfg.TimerIntId, s_Cfg.TimerIntCtl);
		EnableClic(s_Cfg.SoftIntId, s_Cfg.SoftIntCtl);
	}
	else
	{
		__asm__ volatile ("csrs mie, %0" :: "r"(s_MieMask) : "memory");
	}
}

extern "C" int TaktArchTrapDispatch(void)
{
	uint32_t cause;
	uint32_t id;

	__asm__ volatile ("csrr %0, mcause" : "=r"(cause));
	id = cause & 0xFFFFu;
	if ((cause & 0x80000000u) == 0u)
	{
		return 0;
	}
	if (id == s_Cfg.TimerIntId)
	{
		WriteCompare(ReadCompare() + s_Period);
		if (s_Cfg.ClicBase != 0u)
		{
			*ClicReg(TAKT_CLIC_INTIP, id) = 0u;
		}
		TaktKernelTickHandler();
		return 0;
	}
	if (id == s_Cfg.SoftIntId)
	{
		*g_TaktSoftIntReg = s_Cfg.SoftIntClrVal;
		if (s_Cfg.ClicBase != 0u)
		{
			*ClicReg(TAKT_CLIC_INTIP, id) = 0u;
		}
		__asm__ volatile ("fence iorw, iorw" ::: "memory");
		++g_TaktSwitchSequence;
		return 1;
	}
	return 0;
}
