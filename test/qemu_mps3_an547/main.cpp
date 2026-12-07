/* Cortex-M55 frame regression: fresh tasks, FP/MVE context and PSPLIM. */
#include <stdint.h>
#include "TaktOS.h"
#include "TaktOSThread.h"

extern "C" void VectorThread(void *);
extern "C" void TestFail(void);
extern "C" void TestDone(void);
static uint32_t s_Done;
alignas(8) static uint8_t s_MemA[TAKTOS_THREAD_MEM_SIZE(1024)];
alignas(8) static uint8_t s_MemB[TAKTOS_THREAD_MEM_SIZE(1024)];
alignas(8) static uint8_t s_MemC[TAKTOS_THREAD_MEM_SIZE(512)];
static volatile uint32_t s_IntegerRuns;

static void Finish(uint32_t Code)
{
	uint32_t block[2] = { 0x20026u, Code };
	register uint32_t r0 __asm("r0") = 0x20u;
	register uintptr_t r1 __asm("r1") = (uintptr_t)block;

	__asm__ volatile ("bkpt 0xab" :: "r"(r0), "r"(r1) : "memory");
	for (;;) {}
}

extern "C" void TestFail(void)
{
	Finish(1u);
}

extern "C" void TestDone(void)
{
	uintptr_t limit;

	__asm__ volatile ("mrs %0, psplim" : "=r"(limit));
	if (limit == 0u || s_IntegerRuns == 0u || *(volatile uint8_t *)0xe000ed23u < 0xc0u)
	{
		TestFail();
	}
	++s_Done;
	if (s_Done == 2u)
	{
		Finish(0u);
	}
}

static void IntegerThread(void *)
{
	for (;;)
	{
		++s_IntegerRuns;
		TaktOSThreadSleep(TaktOSCurrentThread(), 1u);
	}
}

int main(void)
{
	TaktOSCfg_t cfg = {};

	cfg.KernClockHz = 32000000u;
	cfg.TickHz = 1000u;
	if (TaktOSInit(&cfg) != TAKTOS_OK ||
		TaktOSThreadCreate(s_MemA, sizeof(s_MemA), VectorThread, (void *)0x12345678u, 20) == nullptr ||
		TaktOSThreadCreate(s_MemB, sizeof(s_MemB), VectorThread, (void *)0x87654321u, 20) == nullptr ||
		TaktOSThreadCreate(s_MemC, sizeof(s_MemC), IntegerThread, nullptr, 10) == nullptr)
	{
		TestFail();
	}
	TaktOSStart();
}
