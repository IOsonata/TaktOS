// RP235xA/B Hazard3: UART0 GP0 TX / GP1 RX, 1 Mbaud, 8N1.
#ifndef KVB_RP2350_BOARD_H
#define KVB_RP2350_BOARD_H

#include "pico_test_board.h"

#define KVB_UART_BAUD 1000000
#define KVB_UART_INT_PRIO 1
#define KVB_UART_DMA true
#define KVB_BOARD_CORE_CLOCK_HZ 150000000u

#endif
