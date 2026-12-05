# KVB platform support for RV32

`kvb_platform_riscv.c` is the RISC-V counterpart of
`../cortex_m/kvb_platform_cortex_m.c`.

| Item | Source |
| --- | --- |
| cycle count, time in microseconds | `mcycle` CSR, high word kept in software |
| interrupt probe | a spare CLIC input made pending through `clicintip` |

The target supplies `kvb_platform_irq_probe_*()`, board and CPU names, and the
vector entry of the spare CLIC input.  See `Targets/R9A02G021/src`.

Single reader rule as on Cortex-M: `kvb_platform_cycle_count()` extends the
32-bit counter in software and must not run from an interrupt handler or from
two threads at once.
