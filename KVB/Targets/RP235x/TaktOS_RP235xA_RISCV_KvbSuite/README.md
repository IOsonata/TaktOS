# RP235xA Hazard3 KVB

Import `ioc/` as `TaktOS_RP235xA_RISCV_KvbSuite`. Link `IOsonata_RP235xA_RISCV`
and `TaktOS_RV32_CLINT` as described in the [RP235x build and capture instructions](../README.md).

## Pico 2 hardware results, 2026-12-12

The [baseline](results/2026-12-12-release-usb-rp235xa.txt) and
[run after the RV32 switch and queue changes](results/2026-12-12-release-usb-rp235xa-optimized.txt)
used the same `Release_USB` settings: Hazard3 RV32IMAC core 0 at 150 MHz,
1 kHz tick, `mcycle`, GCC 15.2.0 and size optimization. Both passed all
12 tests and completed 64 TIMER0 alarm 0 probes without trigger or ISR
errors. The [Cortex-M33 run](../TaktOS_RP235xA_ARM_KvbSuite/README.md)
used the same clock and workload with DWT CYCCNT timing.

| KVB measurement | Hazard3 before | Hazard3 after | Cortex-M33 |
|---|---:|---:|---:|
| Cooperative yields/s | 771,956 | 870,993 | 1,362,901 |
| 16-byte queue send/receive pairs/s | 271,962 | 439,760 | 404,333 |
| Semaphore wake, pass 2 average (cycles) | 277 | 255 | 230 |
| Queue wake, pass 2 average (cycles) | 411 | 293 | 272 |
| Mutex wake, pass 2 average (cycles) | 313 | 297 | 270 |
| Interrupt callback to thread, average (cycles) | 385 | 359 | 296 |
| Software trigger to thread, average (cycles) | 1,233 | 1,205 | 931 |

Yield rates use the 10-second measurement window. The queue throughput
test uses one thread and checks the payload. Throughput rose 61.7% on
Hazard3. The separate blocked receiver test took 118 fewer cycles on
every second-pass sample. Mutex wake time improved on average, but the
second-pass maximum rose from 422 to 753 cycles (sample 20 in the new run).

The interrupt callback posts a semaphore. Average callback-to-thread
latency fell from 2.57 to 2.39 us, but the maximum rose from 1,745 to
2,086 cycles (13.91 us). Both maxima occurred on sample 1. Including
alarm setup and HAL dispatch, trigger-to-thread latency peaked at
11,435 cycles (76.23 us), up from 10,984 cycles, also on sample 1.

All 80 sleep samples matched the requested kernel tick counts. In the
new run the separate jitter test measured 28 intervals between 4 and
39 us shorter than nominal. The largest difference was on a one-tick
sleep, compared with 38 us before.

### Before the IOsonata library split

The [earlier RP2350 capture](results/2026-12-12-release-usb.txt) also
passed all 12 tests and all 64 interrupt probes. Callback-to-thread
latency averaged 371 cycles (2.47 us). Software trigger to thread averaged
1,204 cycles (8.03 us) and peaked at 10,617 cycles (70.78 us) on the
first sample. Maximum sleep jitter was 39 us.
