/**-------------------------------------------------------------------------
 * @file    kvb_config_rp235x.h
 * @brief   KVB build configuration for RP235x Cortex-M33 or Hazard3 core 0.
 *
 * Forced into every TU with -include in the Eclipse project settings, so
 * its values land before the #ifndef guarded defaults of include/kvb_config.h.
 *
 * The platform port measures cycles with DWT on Arm or mcycle on RISC-V.
 * -------------------------------------------------------------------------*/
#ifndef KVB_CONFIG_RP235X_H
#define KVB_CONFIG_RP235X_H

#define KVB_PORT_TAKTOS         1
#define KVB_CORE_CLOCK_HZ       150000000u
#define KVB_TICK_HZ             1000u

#ifdef __arm__
#define KVB_CORTEX_M_PROBE_DWT  1
#endif

/* Same 10 s window as the other targets */
#define KVB_MEASUREMENT_MS      10000u
#define KVB_WARMUP_MS           100u

/* The runner formats log lines (vsnprintf, newlib-nano) */
#define KVB_RUNNER_STACK_SIZE        1280u
#ifdef __arm__
#define KVB_DEFAULT_STACK_SIZE       512u
#else
#define KVB_DEFAULT_STACK_SIZE       384u
#endif
#define KVB_TEST_THREAD_STACK_SIZE   KVB_DEFAULT_STACK_SIZE
#define KVB_SCHED_WORKER_STACK_SIZE  KVB_DEFAULT_STACK_SIZE
#define KVB_RT_THREAD_STACK_SIZE     KVB_DEFAULT_STACK_SIZE
#define KVB_SYNC_THREAD_STACK_SIZE   KVB_DEFAULT_STACK_SIZE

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

#endif /* KVB_CONFIG_RP235X_H */
