#ifndef _UART_H_
#define _UART_H_

#include "driver/uart.h"
#include "esp_log.h"
#include "esp_err.h"

/* ---------------- UART1 ---------------- */
#define MIN_UART_NUM                UART_NUM_1
#define MIN_UART_BAUD               115200
#define MIN_UART_TX_PIN             17
#define UART_TX_BUF_SIZE            1024
#define UART_RX_BUF_SIZE            256

void min_uart_init(void);

#endif