#include <stdint.h>
#include "riscv_irq.h"
extern void TestIrqDispatch(uint32_t *frame);
__attribute__((naked)) void TestIrqEntry(void)
{
	__asm__ volatile (
		RISCV_IRQ_SAVE
		"mv a0, sp\n"
		"call TestIrqDispatch\n"
		RISCV_IRQ_RESTORE
	);
}
