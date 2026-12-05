/**-------------------------------------------------------------------------
 * @file    board.h
 * @brief   FPB-R9A02G021 board definitions for the KVB benchmark.
 *
 * UART console: SAU UART0 on the on-board J-Link OB virtual COM port,
 * TxD0_B P302, RxD0_B P303 (R31 and R33 fitted, E56 closed: board
 * defaults).  PSEL 0x11 (SAU) is IOPINOP_FUNC16.  Configure RX before TX
 * in the pin map, main.cpp does.
 *
 * Core clock: 48 MHz, the HOCO default of the IOsonata R9A02G021 startup.
 * -------------------------------------------------------------------------*/
#ifndef __BOARD_H__
#define __BOARD_H__

#include "coredev/iopincfg.h"

/* --- UART pins (SAU UART0 -> J-Link OB VCOM) --- */
#define UART_RX_PORT    3
#define UART_RX_PIN     3
#define UART_RX_PINOP   IOPINOP_FUNC16
#define UART_TX_PORT    3
#define UART_TX_PIN     2
#define UART_TX_PINOP   IOPINOP_FUNC16
#define UART_DEVNO      0

/* Shared main.cpp defaults: 115200 baud, DMA on.  The SAU UART runs
 * interrupt driven here, level 6 sits above the kernel software interrupt
 * (level 1) and below the tick (level 8). */
#define KVB_UART_BAUD       115200
#define KVB_UART_INT_PRIO   6
#define KVB_UART_DMA        false

/* --- Core clock --- */
#define KVB_BOARD_CORE_CLOCK_HZ    48000000u

#endif /* __BOARD_H__ */
