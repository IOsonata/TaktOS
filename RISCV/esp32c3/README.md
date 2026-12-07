# ESP32-C3 uses the generic RV32 port

The obsolete C3-specific context and peripheral implementation has been
removed. Build `RISCV/rv32/intmtx/ioc` with `Debug_imc` or `Release_imc` and use
the IOsonata C3 MCU library for startup, vectors, routing and the tick.

See [C3 integration](../README_esp32c3.md).
