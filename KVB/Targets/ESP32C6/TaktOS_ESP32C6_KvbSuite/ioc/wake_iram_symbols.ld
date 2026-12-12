/* This file MUST follow the IOsonata device script on the link command.
 * References present before script parsing can activate the common script's
 * PROVIDE definitions. Define the final copy bounds
 * after those defaults; placement alone does not set startup's copy range.
 */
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
ASSERT(MSIP_IRQHandler >= __iram_start__ && MSIP_IRQHandler < __iram_end__,
	"Wake IRAM: software interrupt entry was not placed in RAM")
ASSERT(SYSTIMER_IRQHandler >= __iram_start__ && SYSTIMER_IRQHandler < __iram_end__,
	"Wake IRAM: timer entry was not placed in RAM")
ASSERT(MSIP_IRQHandler != SYSTIMER_IRQHandler,
	"Wake IRAM: software and timer interrupts must have separate entries")
ASSERT(TaktArchTickHandler >= __iram_start__ && TaktArchTickHandler < __iram_end__,
	"Wake IRAM: tick handler was not placed in RAM")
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
