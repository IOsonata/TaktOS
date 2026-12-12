# RP235xA Hazard3 KVB

Import `ioc/` as `TaktOS_RP235xA_RISCV_KvbSuite`. Link `IOsonata_RP235xA_RISCV`
and `TaktOS_RV32_CLINT` as described in the [RP235x build and capture instructions](../README.md).

## Pico 2 hardware results, 2026-12-12

The [complete USB CDC log](results/2026-12-12-release-usb.txt) from Pico 2
(RP2350A, 150 MHz) contains all 12 individual results and the summary:
12 passed, zero failed, unsupported, skipped or invalid. This run predates
the IOsonata package split.

The TIMER0 alarm 0 interrupt probe completed 64 samples with zero trigger
or ISR errors. The average ISR-to-thread latency was 371 cycles (2.47 us).
The average from software trigger to thread was 1,204 cycles (8.03 us),
including alarm setup and HAL dispatch. The longest was 10,617 cycles
(70.78 us) on the first sample.

The sleep test matched the requested kernel tick counts in all 80 samples.
The separate jitter test measured all 28 intervals shorter than their nominal
durations. The largest difference was 39 us for a one-tick request.
