/*
 * TaktOS RV32 context and software interrupt dispatch.
 * MIT License. Copyright (c) 2026 I-SYST inc.
 * Startup, vectors, clocks and peripheral routing belong to the HAL/application.
 */
#include <stddef.h>
#include <stdint.h>
#include "TaktKernel.h"
#include "TaktOSThread.h"
#include "port_rv32.h"

extern "C" void TaktOSThreadExit(void);
extern "C" const uint32_t g_TaktArchTickIrq;
extern "C" const uint32_t g_TaktArchIsrMode;
extern "C" void TaktArchTickHandler(void);
extern "C" {
uint32_t g_TaktSoftIntTrigVal = 1u;
uint32_t g_TaktSoftIntClrVal = 0u;
uint32_t g_TaktRiscvIsrTest = TAKT_RISCV_ISR_TEST_NONE;
volatile uint32_t g_TaktSwitchSequence;
}

static_assert(offsetof(TaktOSThread_t, pSp) == TCB_SP, "TCB stack offset");
static_assert((FRAME_SIZE & 15u) == 0u, "RV32 frame alignment");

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

bool TaktKernelHandlerAssign(uintptr_t HandlerBaseAddr)
{
	(void)HandlerBaseAddr;
	g_TaktSoftIntTrigVal = g_Rv32SoftIntSetValue;
	g_TaktSoftIntClrVal = g_Rv32SoftIntClearValue;
	g_TaktRiscvIsrTest = g_TaktArchIsrMode;
	if (g_TaktRiscvIsrTest == TAKT_RISCV_ISR_TEST_MPP)
	{
		__asm__ volatile ("csrc mstatus, %0" :: "r"(0x1800u) : "memory");
	}
	return false;
}

extern "C" int TaktArchTrapDispatch(void)
{
	uint32_t cause;
	uint32_t id;

	__asm__ volatile ("csrr %0, mcause" : "=r"(cause));
	id = cause & 0xFFFu;
	if ((cause & 0x80000000u) == 0u)
	{
		return 0;
	}
	if (id == g_TaktArchTickIrq)
	{
		TaktArchTickHandler();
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
