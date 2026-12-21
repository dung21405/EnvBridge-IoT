#ifndef __RING_BUFFER_CHAR_H__
#define __RING_BUFFER_CHAR_H__

#include <stdint.h>
#include <stdbool.h>


typedef struct {
    uint16_t tail_index;
    uint16_t head_index;
    uint16_t fill_size;
    uint16_t buffer_size;
    uint8_t* buffer;
} ring_buffer_t;

void ring_buffer_init(ring_buffer_t* ring_buffer, void* buffer, uint16_t len);
void ring_buffer_push(ring_buffer_t* ring_buffer, uint8_t c);
uint8_t ring_buffer_pop(ring_buffer_t* ring_buffer);
bool ring_buffer_empty(ring_buffer_t* ring_buffer);
bool ring_buffer_full(ring_buffer_t* ring_buffer);

#endif // __RING_BUFFER_CHAR_H__

