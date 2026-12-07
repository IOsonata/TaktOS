/**-------------------------------------------------------------------------
 * @file    board.h
 * @brief   ESP32-C3-DevKitM-1 board definitions for the KVB benchmark.
 *
 * UART console: UART0, TX GPIO21, RX GPIO20, wired to the on-board
 * USB-to-UART bridge (the "UART" USB connector).  The pin function is the
 * GPIO matrix signal, see esp32xx_uart.h.
 *
 * Core clock: 160 MHz, the default of the IOsonata ESP32-C3 start-up
 * (40 MHz crystal, PLL).
 * -------------------------------------------------------------------------*/
#ifndef __BOARD_H__
#define __BOARD_H__

#include "coredev/iopincfg.h"
#include "esp32xx_uart.h"

/* --- UART pins (UART0 -> USB-to-UART bridge) --- */
#define UART_RX_PORT    0
#define UART_RX_PIN     20
#define UART_RX_PINOP   ESP32_PINOP_U0RXD
#define UART_TX_PORT    0
#define UART_TX_PIN     21
#define UART_TX_PINOP   ESP32_PINOP_U0TXD
#define UART_DEVNO      0

#define KVB_UART_BAUD       1000000
#define KVB_UART_INT_PRIO   1
#define KVB_UART_DMA        false

#define KVB_BOARD_CORE_CLOCK_HZ    160000000u

#endif /* __BOARD_H__ */
