/* Application-only diagnostic, passed before IOsonata's normal C6 script.
 * Select the wake code before the common .text wildcard consumes it.
 * Include the existing IRAM code in one contiguous startup copy, with the
 * HAL vector table first. Memory regions and startup remain HAL-owned.
 */
SECTIONS
{
	.kvb.wake.iram : ALIGN(256)
	{
		KEEP(*(.iram.text.vectors))
		. = ALIGN(4);
		KEEP(*(.iram.text))
		*(.iram.text.*)
		*libTaktOS_RV32.a:*(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		*kvb_port_taktos.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		*kvb_test_time.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		*kvb_platform_riscv.o(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		*libgcc.a:*(.text .text.* .rodata .rodata.* .srodata .srodata.*)
		. = ALIGN(4);
	} > IRAM AT > FLASH
}
INSERT BEFORE .text;

/* Use IOsonata's existing executable-RAM copy symbols for this output. */
__iram_start__ = ADDR(.kvb.wake.iram);
__iram_end__ = ADDR(.kvb.wake.iram) + SIZEOF(.kvb.wake.iram);
__iram_loc__ = LOADADDR(.kvb.wake.iram);
__iram_size__ = SIZEOF(.kvb.wake.iram);
__iram_data_start__ = ADDR(.kvb.wake.iram);

ASSERT(RISCV_VectorTable == __iram_start__,
	"Wake IRAM: vector table must remain first")
ASSERT(SIZEOF(.iram.text) == 0,
	"Wake IRAM: executable-RAM input escaped the startup copy")
ASSERT(TaktHalTrapDispatch >= __iram_start__ && TaktHalTrapDispatch < __iram_end__,
	"Wake IRAM: trap dispatch was not placed in RAM")
ASSERT(TaktOSSemGiveSlowPath >= __iram_start__ && TaktOSSemGiveSlowPath < __iram_end__,
	"Wake IRAM: semaphore wake was not placed in RAM")
ASSERT(TaktQueueHandoffToReceiver >= __iram_start__ && TaktQueueHandoffToReceiver < __iram_end__,
	"Wake IRAM: queue handoff was not placed in RAM")
ASSERT(TaktOSMutexUnlockSlowPath >= __iram_start__ && TaktOSMutexUnlockSlowPath < __iram_end__,
	"Wake IRAM: mutex handoff was not placed in RAM")
ASSERT(kvb_sem_post >= __iram_start__ && kvb_sem_post < __iram_end__,
	"Wake IRAM: KVB kernel adapter was not placed in RAM")
ASSERT(kvb_platform_cycle_count >= __iram_start__ && kvb_platform_cycle_count < __iram_end__,
	"Wake IRAM: cycle counter was not placed in RAM")
