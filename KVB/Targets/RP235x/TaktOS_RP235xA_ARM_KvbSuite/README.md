# RP235xA Cortex-M33 KVB

Import `ioc/` as `TaktOS_RP235xA_ARM_KvbSuite`. Link `IOsonata_RP235xA`
and `TaktOS_M33` as described in the [RP235x build and capture instructions](../README.md).

## Pico 2 hardware results, 2026-12-12

The [complete USB CDC log](results/2026-12-12-release-usb.txt) from
`Release_USB` on RP2350A core 0 contains 12 passes and no failures,
unsupported, skipped or invalid tests. The Cortex-M33 ran at 150 MHz
with a 1 kHz tick, soft float and DWT CYCCNT timing.

All 64 TIMER0 alarm 0 probes completed without trigger or ISR errors.
The interrupt callback posted a semaphore to wake the waiting thread.

| Interval | Average | Maximum (sample 1) |
|---|---:|---:|
| Callback to thread | 296 cycles (1.97 us) | 1,274 cycles (8.49 us) |
| Software trigger to thread, including alarm setup and HAL dispatch | 931 cycles (6.21 us) | 7,485 cycles (49.90 us) |

The separate thread-to-thread wake tests measured 230 cycles for a
semaphore, 272 for a queue and 270 for a mutex. In each case the minimum
and maximum were identical on the second pass.

All 80 sleep samples matched the requested kernel tick counts. The
separate jitter test measured 28 intervals between 3 and 17 us shorter
than nominal. The largest difference occurred on a one-tick sleep.
