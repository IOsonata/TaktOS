/**-------------------------------------------------------------------------
 * @file    kvb_platform_r9a02g021.cpp
 *
 * @brief   KVB platform overrides for the FPB-R9A02G021.
 *
 * Provides:
 *
 *   - board and CPU identification strings used in KVB run reports
 *   - interrupt probe on CLIC input 50 (IELSR31), a spare input.  It is
 *     made pending through clicintip.  The vector entry below replaces the
 *     weak one of the IOsonata Vectors_R9A02.c.
 *
 * Cycle count and time come from ports/platforms/riscv.
 * -------------------------------------------------------------------------*/
#include <stddef.h>
#include <stdint.h>

#include "r9a02g021.h"
#include "kvb_platform_port.h"
#include "kvb_config.h"

#include "system_r9a02.h"
#include "interrupt_r9a02.h"
#include "clic.h"

#define KVB_R9A02G021_PROBE_ID   (R9A02_CLIC_ID_IELSR0 + 31u)

extern "C" KvbStatus kvb_platform_riscv_clic_probe_init(uintptr_t ctrl_base, uint32_t id, uint8_t ctl,
                                                        KvbPlatformIrqHandler handler, void *arg);
extern "C" KvbStatus kvb_platform_riscv_clic_probe_trigger(void);
extern "C" KvbStatus kvb_platform_riscv_clic_probe_disable(void);
extern "C" void kvb_platform_riscv_clic_probe_handler(void);


/* Hardware vectored entry of the probe input */
extern "C" __attribute__((interrupt("machine"), used)) void IELSR31_IRQHandler(void)
{
	kvb_platform_riscv_clic_probe_handler();
}

extern "C" KvbStatus kvb_platform_irq_probe_init(KvbPlatformIrqHandler handler, void *arg)
{
    return kvb_platform_riscv_clic_probe_init(R9A02_CLIC_CTRL_BASE, KVB_R9A02G021_PROBE_ID,
                                              KVB_R9A02G021_PROBE_CTL, handler, arg);
}

extern "C" KvbStatus kvb_platform_irq_probe_trigger(void)
{
    return kvb_platform_riscv_clic_probe_trigger();
}

extern "C" KvbStatus kvb_platform_irq_probe_disable(void)
{
    return kvb_platform_riscv_clic_probe_disable();
}

extern "C" const char *kvb_platform_irq_probe_name(void)
{
    return "CLIC IELSR31";
}

extern "C" const char *kvb_platform_board_name(void)
{
    return "FPB-R9A02G021";
}

extern "C" const char *kvb_platform_cpu_name(void)
{
    return "RV32IMAC Zba Zbb Zbs @ 48 MHz (R9A02G021)";
}
