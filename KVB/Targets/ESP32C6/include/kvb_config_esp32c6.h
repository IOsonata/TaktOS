/**-------------------------------------------------------------------------
 * @file    kvb_config_esp32c6.h
 * @brief   KVB build configuration for the ESP32-C6-DevKitC-1.
 *
 * Forced into every TU with -include in the Eclipse project settings, so
 * its values land before the #ifndef guarded defaults of include/kvb_config.h.
 *
 * Memory: 377 KB of data RAM, stack sizes are not a constraint.  RV32
 * thread frames are larger than Cortex-M ones: the kernel frame is 128 B
 * and the IOsonata interrupt entry adds its own frame on the stack of the
 * interrupted thread.
 *
 * Timing: the ESP32-C6 has no standard cycle counter.  CPU cycles are
 * counted in MPCCR, CSR 0x7E2, which the IOsonata start-up enables.
 * -------------------------------------------------------------------------*/
#ifndef KVB_CONFIG_ESP32C6_H
#define KVB_CONFIG_ESP32C6_H

#define KVB_PORT_TAKTOS         1
#define KVB_CORE_CLOCK_HZ       160000000u
#define KVB_TICK_HZ             1000u

/* Cycle counter CSR read by ports/platforms/riscv */
#define KVB_RISCV_CYCLE_CSR     "0x7E2"

/* Rate of the core-local timer MTIME in Hz, 0 = the CPU clock.  The manual
 * does not state the clock of MTIME.  Measured: it counts at the CPU clock
 * (TIME_SLEEP_001 shows no error against the cycle counter at 160 MHz). */
#define KVB_ESP32C6_MTIME_HZ    0u

/* Same 10 s window as the other targets */
#define KVB_MEASUREMENT_MS      10000u
#define KVB_WARMUP_MS           100u

/* The runner formats log lines (vsnprintf, newlib-nano) */
#define KVB_RUNNER_STACK_SIZE        2048u
#define KVB_DEFAULT_STACK_SIZE       1024u
#define KVB_TEST_THREAD_STACK_SIZE   KVB_DEFAULT_STACK_SIZE
#define KVB_SCHED_WORKER_STACK_SIZE  KVB_TEST_THREAD_STACK_SIZE
#define KVB_RT_THREAD_STACK_SIZE     KVB_TEST_THREAD_STACK_SIZE
#define KVB_SYNC_THREAD_STACK_SIZE   KVB_TEST_THREAD_STACK_SIZE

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

/* Interrupt probe: CPU interrupt 8, priority 4 of 15.  CPU interrupts 3, 4
 * and 7 are core-local, 2 is the IOsonata UART0, 6 the IOsonata GPIO. */
#define KVB_ESP32C6_PROBE_CPU_INT    8u
#define KVB_ESP32C6_PROBE_PRIO       4u

#endif /* KVB_CONFIG_ESP32C6_H */
