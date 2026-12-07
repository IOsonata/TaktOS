/**-------------------------------------------------------------------------
 * @file    kvb_platform_esp32c6.cpp
 *
 * @brief   KVB platform overrides for the ESP32-C6-DevKitC-1.
 *
 * Provides:
 *
 *   - board and CPU identification strings used in KVB run reports
 *   - interrupt probe on the software interrupt source FROM_CPU_INTR1
 *     (INTPRI_CPU_INTR_FROM_CPU_1_REG).  It is a peripheral source: routed
 *     through the interrupt matrix to a CPU interrupt and served by the
 *     IOsonata handler, as a driver interrupt is.  Level type, the handler
 *     clears the register.
 *   - kvb_taktos_platform_cfg(): chip set-up of the TaktOS RV32 library
 *
 * Cycle count and time come from ports/platforms/riscv, reading MPCCR
 * (CSR 0x7E2, see kvb_config_esp32c6.h).
 * -------------------------------------------------------------------------*/
#include <stddef.h>
#include <stdint.h>

#include "esp32xx.h"
#include "esp32xx_irq.h"
#include "kvb_platform_port.h"
#include "kvb_config.h"

#include "TaktOS.h"
#include "TaktKernel.h"
#include "TaktKernelTick.h"
#include "coredev/timer.h"
#include "coredev/system_core_clock.h"

/* Interrupt matrix source and trigger register of FROM_CPU_INTR1.
 * ESP-IDF soc/esp32c6: interrupts.h, intpri_reg.h */
#define KVB_ESP32C6_PROBE_SOURCE    23u
#define KVB_ESP32C6_PROBE_REG       (*(volatile uint32_t *)(ESP32_INTPRI_BASE + 0x94u))

static KvbPlatformIrqHandler s_ProbeHandler;
static void *s_ProbeArg;
static bool s_ProbeReady;
static TimerDev_t s_TickTimer;

/* Application integration uses the existing port functions and Timer API. */
extern "C" void kvb_taktos_platform_cfg(TaktOSCfg_t *cfg)
{
	cfg->KernClockHz = SystemCoreClockGet();
	cfg->SoftIntAddr = ESP32_CLINT_M_BASE;
}

extern "C" bool TaktKernelHandlerAssign(uintptr_t HandlerBaseAddr)
{
	(void)HandlerBaseAddr;
	g_TaktSoftIntTrigVal = 1u;
	g_TaktSoftIntClrVal = 0u;
	g_TaktRiscvIsrTest = TAKT_RISCV_ISR_TEST_MPP;
	/* All tasks run in M-mode. On this U-capable core, mret clears MPP. */
	__asm__ volatile ("csrc mstatus, %0" :: "r"(0x1800u) : "memory");
	return false;
}

static void kvb_tick_isr(TimerDev_t *pTimer, int TrigNo, void *pContext)
{
	(void)pTimer;
	(void)TrigNo;
	(void)pContext;
	TaktKernelTickHandler();
}

extern "C" void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz,
	TaktOSTickClockSrc_t TickClockSrc, uint32_t TickPriority)
{
	TimerCfg_t cfg = {};
	uint32_t priority = TickPriority != 0u ? TickPriority : 1u;
	uint64_t period;
	uint64_t actual;
	uint64_t error;
	bool ready;
	uint32_t mask = 1u << 3;

	(void)KernClockHz;
	(void)TickClockSrc;
	TaktOSDisableInterrupts();
	__asm__ volatile ("csrc mie, %0" :: "r"(mask) : "memory");
	__asm__ volatile ("csrc mideleg, %0" :: "r"(mask) : "memory");
	*g_TaktSoftIntReg = g_TaktSoftIntClrVal;
	if (TickHz == 0u)
	{
		for (;;)
		{
			__asm__ volatile ("wfi");
		}
	}
	if (priority > 31u)
	{
		priority = 31u;
	}
	cfg.DevNo = TimerGetHighFreqDevNo();
	cfg.ClkSrc = TIMER_CLKSRC_DEFAULT;
	/* 1000 counter ticks per scheduler tick, rounded by the Timer driver. */
	cfg.Freq = TickHz <= UINT32_MAX / 1000u ? TickHz * 1000u : 0u;
	cfg.IntPrio = (int)(1u + (priority - 1u) * 14u / 30u);
	period = (1000000000ULL + TickHz / 2u) / TickHz;
	ready = TimerInit(&s_TickTimer, &cfg);
	/* Some HAL timers enable global delivery during Init. The trigger is
	 * still disarmed; hold interrupts until the first task's mret. */
	TaktOSDisableInterrupts();
	if (ready)
	{
		actual = nsTimerEnableTrigger(&s_TickTimer, 0, period,
			TIMER_TRIG_TYPE_CONTINUOUS, kvb_tick_isr, NULL);
		error = actual > period ? actual - period : period - actual;
		ready = actual != 0u && s_TickTimer.Freq != 0u &&
			error <= (1000000000ULL + s_TickTimer.Freq - 1u) / s_TickTimer.Freq;
	}
	if (!ready)
	{
		/* Do not run a scheduler with a missing or out-of-range tick. */
		for (;;)
		{
			__asm__ volatile ("wfi");
		}
	}
	__asm__ volatile ("csrs mie, %0" :: "r"(mask) : "memory");
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
}

/* Runs in the IOsonata interrupt handler */
static void kvb_esp32c6_probe_isr(void)
{
    KVB_ESP32C6_PROBE_REG = 0u;
    __asm__ volatile ("fence iorw, iorw" ::: "memory");

    if (s_ProbeHandler != nullptr) {
        s_ProbeHandler(s_ProbeArg);
    }
}

extern "C" KvbStatus kvb_platform_irq_probe_init(KvbPlatformIrqHandler handler, void *arg)
{
    if (handler == nullptr) {
        return KVB_ERR_INVALID_ARG;
    }

    s_ProbeHandler = handler;
    s_ProbeArg = arg;
    KVB_ESP32C6_PROBE_REG = 0u;

    /* The core has user mode and a CPU interrupt can be delegated to it
     * through mideleg.  A delegated interrupt is never pending in machine
     * mode: the matrix shows the request and the machine-mode pending bit
     * stays clear.  Take this one back, as ESP-IDF does for every interrupt
     * it allocates (esp_intr_alloc, RV_CLEAR_CSR(mideleg, BIT(intr))).
     * Measured on the ESP32-C6-DevKitC-1: mideleg reads 0x111 after the boot
     * ROM, so CPU interrupts 0, 4 and 8 are delegated. */
    uint32_t bit = 1u << KVB_ESP32C6_PROBE_CPU_INT;
    __asm__ volatile ("csrc mideleg, %0" :: "r"(bit) : "memory");

    if (!Esp32EnableSourceIrq(KVB_ESP32C6_PROBE_SOURCE, KVB_ESP32C6_PROBE_CPU_INT,
                              KVB_ESP32C6_PROBE_PRIO, kvb_esp32c6_probe_isr)) {
        return KVB_ERR_UNSUPPORTED;
    }
    s_ProbeReady = true;

    return KVB_OK;
}

extern "C" KvbStatus kvb_platform_irq_probe_trigger(void)
{
    if (!s_ProbeReady) {
        return KVB_ERR_UNSUPPORTED;
    }

    KVB_ESP32C6_PROBE_REG = 1u;
    __asm__ volatile ("fence iorw, iorw" ::: "memory");

    return KVB_OK;
}

extern "C" KvbStatus kvb_platform_irq_probe_disable(void)
{
    if (!s_ProbeReady) {
        return KVB_ERR_UNSUPPORTED;
    }

    KVB_ESP32C6_PROBE_REG = 0u;
    Esp32DisableSourceIrq(KVB_ESP32C6_PROBE_SOURCE, KVB_ESP32C6_PROBE_CPU_INT);
    s_ProbeReady = false;

    return KVB_OK;
}

extern "C" const char *kvb_platform_irq_probe_name(void)
{
    return "INTMTX FROM_CPU_INTR1";
}

extern "C" const char *kvb_platform_board_name(void)
{
    return "ESP32-C6-DevKitC-1";
}

extern "C" const char *kvb_platform_cpu_name(void)
{
#if defined(KVB_ESP32C6_WAKE_IRAM_DIAGNOSTIC)
	return "RV32IMAC @ 160 MHz (ESP32-C6; wake IRAM diagnostic)";
#else
    return "RV32IMAC @ 160 MHz (ESP32-C6)";
#endif
}
