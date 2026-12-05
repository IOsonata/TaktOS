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
#include "takt_esp32c6.h"

/* Interrupt matrix source and trigger register of FROM_CPU_INTR1.
 * ESP-IDF soc/esp32c6: interrupts.h, intpri_reg.h */
#define KVB_ESP32C6_PROBE_SOURCE    23u
#define KVB_ESP32C6_PROBE_REG       (*(volatile uint32_t *)(ESP32_INTPRI_BASE + 0x94u))

static KvbPlatformIrqHandler s_ProbeHandler;
static void *s_ProbeArg;
static bool s_ProbeReady;

/* Called by the TaktOS port before TaktOSInit() */
extern "C" void kvb_taktos_platform_cfg(TaktOSCfg_t *cfg)
{
    (void)TaktEsp32c6Init(KVB_ESP32C6_MTIME_HZ);
    cfg->KernClockHz = TaktEsp32c6CoreClock();
    cfg->SoftIntAddr = TaktEsp32c6SoftIntAddr();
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
    return "RV32IMAC @ 160 MHz (ESP32-C6)";
}
