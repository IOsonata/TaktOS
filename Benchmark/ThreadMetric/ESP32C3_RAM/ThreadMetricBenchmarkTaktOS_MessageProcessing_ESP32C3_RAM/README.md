# Legacy ESP32-C3 RAM Thread-Metric experiment

This unvalidated JTAG bring-up project is not a runnable C3 integration.
Its linked kernel sources now use the shared RV32 implementation. Its local
startup, console and benchmark adapter predate the current IOsonata port
and still need migration. Changing kernel links does not validate them.

Use the IOsonata ESP32C3 `UartPrbsTxTestTaktOS` project to exercise the
current C3 integration with the unchanged shared UART example. See
[TaktOS C3 integration](../../../../RISCV/README_esp32c3.md).
