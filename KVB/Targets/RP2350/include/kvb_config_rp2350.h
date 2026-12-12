/**-------------------------------------------------------------------------
 * @file    kvb_config_r9a02g021.h
 * @brief   KVB build configuration for the Pico 2 Hazard3.
 *
 * Forced into every TU with -include in the Eclipse project settings, so
 * its values land before the #ifndef guarded defaults of include/kvb_config.h.
 *
 * Interrupt handlers use the interrupted thread stack. The fixed
 * RV32 context frame is included in TAKTOS_THREAD_MEM_SIZE.
 *
 * Timing: mcycle at the core clock, see ports/platforms/riscv.
 * -------------------------------------------------------------------------*/
#ifndef KVB_CONFIG_RP2350_H
#define KVB_CONFIG_RP2350_H

#define KVB_PORT_TAKTOS         1
#define KVB_CORE_CLOCK_HZ       150000000u
#define KVB_TICK_HZ             1000u

/* Same 10 s window as the other targets */
#define KVB_MEASUREMENT_MS      10000u
#define KVB_WARMUP_MS           100u

/* The runner formats log lines (vsnprintf, newlib-nano) */
#define KVB_RUNNER_STACK_SIZE        1280u
#define KVB_DEFAULT_STACK_SIZE       384u
#define KVB_TEST_THREAD_STACK_SIZE   384u
#define KVB_SCHED_WORKER_STACK_SIZE  384u
#define KVB_RT_THREAD_STACK_SIZE     384u
#define KVB_SYNC_THREAD_STACK_SIZE   384u

#define KVB_WORKER_THREAD_COUNT 3u
#define KVB_QUEUE_DEPTH         8u
#define KVB_QUEUE_MESSAGE_SIZE  16u
#define KVB_LOG_BUFFER_SIZE     192u

#define KVB_USE_SYSLOG          1
#ifndef KVB_USB_CDC
#define KVB_LOG_REPLAY          1
#endif

#define UARTFIFOSIZE            CFIFO_MEMSIZE(256)

#define KVB_MAX_REGISTERED_TESTS 16u
#define KVB_THROUGHPUT_BATCH    256u

#define KVB_ENABLE_RT_TESTS          1u
#define KVB_RT_LATENCY_ITERATIONS    64u
#define KVB_RT_JITTER_ITERATIONS     32u

#endif /* KVB_CONFIG_RP2350_H */
