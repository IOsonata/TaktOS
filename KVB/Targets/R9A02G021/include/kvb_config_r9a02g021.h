/**-------------------------------------------------------------------------
 * @file    kvb_config_r9a02g021.h
 * @brief   KVB build configuration for the FPB-R9A02G021.
 *
 * Forced into every TU with -include in the Eclipse project settings, so
 * its values land before the #ifndef guarded defaults of include/kvb_config.h.
 *
 * Memory budget: 12 KB of data RAM at 0x20004000 (the 4 KB at 0x20000000
 * holds the DTC vector table and ECC-off code).  RV32 thread frames are
 * larger than Cortex-M ones: the kernel frame is 128 B and the IOsonata
 * interrupt entry adds 80 B per nesting level, so the helper threads get
 * 384 B of usable stack instead of the 128 B of the Cortex-M0 target.
 *
 * Timing: mcycle at the core clock, see ports/platforms/riscv.
 * -------------------------------------------------------------------------*/
#ifndef KVB_CONFIG_R9A02G021_H
#define KVB_CONFIG_R9A02G021_H

#define KVB_PORT_TAKTOS         1
#define KVB_CORE_CLOCK_HZ       48000000u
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

#define UARTFIFOSIZE            CFIFO_MEMSIZE(256)

#define KVB_MAX_REGISTERED_TESTS 16u
#define KVB_THROUGHPUT_BATCH    256u

#define KVB_ENABLE_RT_TESTS          1u
#define KVB_RT_LATENCY_ITERATIONS    64u
#define KVB_RT_JITTER_ITERATIONS     32u

/* Interrupt probe: a spare CLIC input, level 4.  The CLIC level is the top
 * 4 bits of clicintctl, the low bits are set. */
#define KVB_R9A02G021_PROBE_CTL      0x4Fu

#endif /* KVB_CONFIG_R9A02G021_H */
