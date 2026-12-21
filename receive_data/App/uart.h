#ifndef _UART_H_
#define _UART_H_

#include <stdint.h>
#include "ring_buffer.h"

void uart_int(void);

void receive_rx(uint8_t data_rx);

bool uart_available(void);

uint8_t uart_read(void);

#endif

