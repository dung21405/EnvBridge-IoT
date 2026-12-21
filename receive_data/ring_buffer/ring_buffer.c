#include "ring_buffer.h"

void ring_buffer_init(ring_buffer_t* ring_buffer, void* buffer, uint16_t len) {
    ring_buffer->tail_index = 0;
    ring_buffer->head_index = 0;
    ring_buffer->fill_size = 0;

    ring_buffer->buffer_size = len;
    ring_buffer->buffer = (uint8_t*)buffer;
}

void ring_buffer_push(ring_buffer_t* ring_buffer, uint8_t c) {
    uint16_t next_tail_index;
    uint16_t next_head_index;

    ring_buffer->buffer[ring_buffer->tail_index] = c;

    next_tail_index = (++ring_buffer->tail_index) % ring_buffer->buffer_size;
    ring_buffer->tail_index = next_tail_index;

    if (ring_buffer->fill_size == ring_buffer->buffer_size) {
        next_head_index = (++ring_buffer->head_index) % ring_buffer->buffer_size;
        ring_buffer->head_index = next_head_index;
    } else {
        ring_buffer->fill_size++;
    }
}

uint8_t ring_buffer_pop(ring_buffer_t* ring_buffer) {
    uint16_t ret = 0;
    uint16_t next_head_index;

    if (ring_buffer->fill_size) {
        ret = ring_buffer->buffer[ring_buffer->head_index];

        next_head_index = (++ring_buffer->head_index) % ring_buffer->buffer_size;
        ring_buffer->head_index = next_head_index;

        ring_buffer->fill_size--;
    }

    return (uint8_t)ret;
}

bool ring_buffer_empty(ring_buffer_t* ring_buffer) {
    return (ring_buffer->fill_size == 0) ? true : false;
}

bool ring_buffer_full(ring_buffer_t* ring_buffer) {
    return (ring_buffer->fill_size == ring_buffer->buffer_size) ? true : false;
}
