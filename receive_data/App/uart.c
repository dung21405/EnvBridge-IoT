#include "uart.h"

#define BUFFER_SIZE 64

uint8_t rx_buffer[BUFFER_SIZE] = {0};
ring_buffer_t ring_buff;

void uart_int(void)
{
	ring_buffer_init(&ring_buff, rx_buffer, BUFFER_SIZE);
}

void receive_rx(uint8_t data_rx)
{
	ring_buffer_push(&ring_buff, data_rx);
}

bool uart_available(void)
{
	return !ring_buffer_empty(&ring_buff);
}

uint8_t uart_read(void)
{
	return ring_buffer_pop(&ring_buff);

}
