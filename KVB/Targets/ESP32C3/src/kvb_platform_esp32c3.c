/*
 * ESP32-C3 KVB identification and interrupt probe, independent of the kernel.
 * MIT License. Copyright (c) 2026 I-SYST inc.
 * Scheduler setup is supplied by the selected kernel and MCU libraries.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp32xx_irq.h"
#include "kvb_config.h"
#include "kvb_platform_port.h"

/* ESP32-C3 TRM v1.4: interrupt source table 8.2 and register 16.14.
 * FROM_CPU1 is separate from FROM_CPU0 used by the TaktOS scheduler. */
#define KVB_ESP32C3_PROBE_SOURCE 51u
#define KVB_ESP32C3_PROBE_REG (*(volatile uint32_t *)0x600C002Cu)

static KvbPlatformIrqHandler s_ProbeHandler;
static void *s_ProbeArg;
static bool s_ProbeReady;

static void kvb_esp32c3_probe_isr(void)
{
	KVB_ESP32C3_PROBE_REG = 0u;
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
	if (s_ProbeHandler != NULL)
	{
		s_ProbeHandler(s_ProbeArg);
	}
}

KvbStatus kvb_platform_irq_probe_init(KvbPlatformIrqHandler handler, void *arg)
{
	if (handler == NULL)
	{
		return KVB_ERR_INVALID_ARG;
	}
	if (s_ProbeReady)
	{
		(void)kvb_platform_irq_probe_disable();
	}
	s_ProbeHandler = handler;
	s_ProbeArg = arg;
	KVB_ESP32C3_PROBE_REG = 0u;
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
	if (!Esp32EnableSourceIrq(KVB_ESP32C3_PROBE_SOURCE,
		KVB_ESP32C3_PROBE_CPU_INT, KVB_ESP32C3_PROBE_PRIO,
		kvb_esp32c3_probe_isr))
	{
		s_ProbeHandler = NULL;
		s_ProbeArg = NULL;
		return KVB_ERR_UNSUPPORTED;
	}
	s_ProbeReady = true;
	return KVB_OK;
}

KvbStatus kvb_platform_irq_probe_trigger(void)
{
	if (!s_ProbeReady)
	{
		return KVB_ERR_UNSUPPORTED;
	}
	KVB_ESP32C3_PROBE_REG = 1u;
	__asm__ volatile ("fence iorw, iorw" ::: "memory");
	return KVB_OK;
}

KvbStatus kvb_platform_irq_probe_disable(void)
{
	if (!s_ProbeReady)
	{
		return KVB_ERR_UNSUPPORTED;
	}
	KVB_ESP32C3_PROBE_REG = 0u;
	Esp32DisableSourceIrq(KVB_ESP32C3_PROBE_SOURCE, KVB_ESP32C3_PROBE_CPU_INT);
	s_ProbeReady = false;
	s_ProbeHandler = NULL;
	s_ProbeArg = NULL;
	return KVB_OK;
}

const char *kvb_platform_irq_probe_name(void)
{
	return "INTMTX FROM_CPU_INTR1";
}

const char *kvb_platform_board_name(void)
{
	return "ESP32-C3-DevKitM-1";
}

const char *kvb_platform_cpu_name(void)
{
	return "RV32IMC @ 160 MHz (ESP32-C3)";
}

const char *kvb_platform_timing_source(void)
{
	return "MPCCR (CSR 0x7E2)";
}
