# RP235xA Hazard3 KVB

Import `ioc/` as `TaktOS_RP235xA_RISCV_KvbSuite`. Link `IOsonata_RP235xA_RISCV`
and `TaktOS_RV32_CLINT` as described in the [RP235x build and capture instructions](../README.md).

## Pico 2 hardware results, 2026-12-12

The [RP235xA Release_USB log](results/2026-12-12-release-usb-rp235xa.txt)
identifies Hazard3 RV32IMAC core 0 at 150 MHz with a 1 kHz tick and
`mcycle` timing. All 12 tests passed. None failed, were skipped, or were
reported as unsupported or invalid.

This is the baseline before the RV32 software interrupt and queue copy
optimizations. Rebuild `TaktOS_RV32_CLINT/Release_imac` and then this
project's `Release_USB` configuration for a comparison run.

All 64 TIMER0 alarm 0 probes completed without trigger or ISR errors.
The interrupt callback posted a semaphore to wake the waiting thread.

| Interval | Average | Maximum (sample 1) |
|---|---:|---:|
| Callback to thread | 385 cycles (2.57 us) | 1,745 cycles (11.63 us) |
| Software trigger to thread, including alarm setup and HAL dispatch | 1,233 cycles (8.22 us) | 10,984 cycles (73.23 us) |

On the second pass, thread-to-thread wake latency was 277 cycles for
the semaphore and 411 cycles for the queue on every sample. Mutex wake
latency averaged 313 cycles and peaked at 422 cycles on sample 15.

All 80 sleep samples matched the requested kernel tick counts. The
separate jitter test measured 28 intervals between 4 and 38 us shorter
than nominal. The largest difference occurred on a one-tick sleep.

### Before the IOsonata library split

The [earlier RP2350 capture](results/2026-12-12-release-usb.txt) also
passed all 12 tests and all 64 interrupt probes. Callback-to-thread
latency averaged 371 cycles (2.47 us). Software trigger to thread averaged
1,204 cycles (8.03 us) and peaked at 10,617 cycles (70.78 us) on the
first sample. Maximum sleep jitter was 39 us.
