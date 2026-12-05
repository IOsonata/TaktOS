/**-------------------------------------------------------------------------
 * @file    kvb_platform_riscv.c
 *
 * @brief   KVB platform support shared by RV32 targets.
 *
 * Provides:
 *
 *   - cycle counter and microsecond time from the mcycle CSR.  The CSR
 *     is 32 bits wide here, the high word is kept in software.  Like the
 *     Cortex-M version this is for a single reader: do not call it from an
 *     interrupt handler or from two threads at once.
 *
 *   - interrupt probe on a CLIC.  A CLIC input is made pending by writing
 *     clicintip, so the probe needs no peripheral.  The target file picks
 *     a spare CLIC input, provides its vector entry and calls
 *     kvb_platform_riscv_clic_probe_handler() from it.
 *
 * Defaults can be overridden by defining these before the build:
 *
 *   KVB_RISCV_CYCLE_CSR     CSR name read for the cycle count, "mcycle"
 * -------------------------------------------------------------------------*/
#include <stdint.h>
#include <stddef.h>

#include "kvb_config.h"
#include "kvb_platform_port.h"

#ifndef KVB_RISCV_CYCLE_CSR
#define KVB_RISCV_CYCLE_CSR "mcycle"
#endif

/* ----- Cycle counter -------------------------------------------------- */

static uint32_t g_last_cycle32;
static uint64_t g_cycle_high;

static inline uint32_t kvb_riscv_read_cycle32(void)
{
    uint32_t v;
    __asm__ volatile ("csrr %0, " KVB_RISCV_CYCLE_CSR : "=r"(v));
    return v;
}

uint64_t kvb_platform_cycle_count(void)
{
    uint32_t now32 = kvb_riscv_read_cycle32();

    if (now32 < g_last_cycle32) {
        g_cycle_high += (1ull << 32);
    }
    g_last_cycle32 = now32;
    return g_cycle_high | (uint64_t)now32;
}

uint32_t kvb_platform_cycle_count32(void)
{
    return kvb_riscv_read_cycle32();
}

uint32_t kvb_platform_cycle_frequency_hz(void)
{
    return (uint32_t)KVB_CORE_CLOCK_HZ;
}

uint64_t kvb_platform_time_us(void)
{
    return (kvb_platform_cycle_count() * 1000000ull) / (uint64_t)KVB_CORE_CLOCK_HZ;
}

/* ----- CLIC interrupt probe ------------------------------------------ */

/* clicint registers of one input, 4 bytes each: ip, ie, attr, ctl */
#define KVB_CLIC_IP(base, id)    (*(volatile uint8_t *)((uintptr_t)(base) + 4u * (id) + 0u))
#define KVB_CLIC_IE(base, id)    (*(volatile uint8_t *)((uintptr_t)(base) + 4u * (id) + 1u))
#define KVB_CLIC_ATTR(base, id)  (*(volatile uint8_t *)((uintptr_t)(base) + 4u * (id) + 2u))
#define KVB_CLIC_CTL(base, id)   (*(volatile uint8_t *)((uintptr_t)(base) + 4u * (id) + 3u))

/* attr: shv = 1 (hardware vectored), trig = positive edge */
#define KVB_CLIC_ATTR_VEC_EDGE   0x03u

typedef struct {
    KvbPlatformIrqHandler handler;
    void *arg;
    uintptr_t base;
    uint32_t id;
    uint8_t ready;
} KvbRiscvClicProbe;

static KvbRiscvClicProbe g_irq_probe;

KvbStatus kvb_platform_riscv_clic_probe_init(uintptr_t ctrl_base, uint32_t id, uint8_t ctl,
                                             KvbPlatformIrqHandler handler, void *arg)
{
    if (handler == 0) {
        return KVB_ERR_INVALID_ARG;
    }

    g_irq_probe.handler = handler;
    g_irq_probe.arg = arg;
    g_irq_probe.base = ctrl_base;
    g_irq_probe.id = id;
    g_irq_probe.ready = 1u;

    KVB_CLIC_IE(ctrl_base, id) = 0u;
    KVB_CLIC_ATTR(ctrl_base, id) = KVB_CLIC_ATTR_VEC_EDGE;
    KVB_CLIC_CTL(ctrl_base, id) = ctl;
    KVB_CLIC_IP(ctrl_base, id) = 0u;
    KVB_CLIC_IE(ctrl_base, id) = 1u;
    __asm__ volatile ("fence" ::: "memory");

    return KVB_OK;
}

KvbStatus kvb_platform_riscv_clic_probe_trigger(void)
{
    if (g_irq_probe.ready == 0u) {
        return KVB_ERR_UNSUPPORTED;
    }

    KVB_CLIC_IP(g_irq_probe.base, g_irq_probe.id) = 1u;
    __asm__ volatile ("fence" ::: "memory");

    return KVB_OK;
}

KvbStatus kvb_platform_riscv_clic_probe_disable(void)
{
    if (g_irq_probe.ready == 0u) {
        return KVB_ERR_UNSUPPORTED;
    }

    KVB_CLIC_IE(g_irq_probe.base, g_irq_probe.id) = 0u;
    KVB_CLIC_IP(g_irq_probe.base, g_irq_probe.id) = 0u;
    g_irq_probe.ready = 0u;
    __asm__ volatile ("fence" ::: "memory");

    return KVB_OK;
}

void kvb_platform_riscv_clic_probe_handler(void)
{
    if (g_irq_probe.handler != 0) {
        g_irq_probe.handler(g_irq_probe.arg);
    }
}
