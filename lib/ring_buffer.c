//
// Created by wolfboy on 11/26/26.
//

#include "error_codes.h"
#include "ring_buffer.h"

#include <stdbool.h>
#include <stdlib.h>

kelp_error_t ring_buffer_init(ring_buff_t* buffer, uint32_t size) {
    buffer->buffer = malloc(size);

    if (buffer->buffer == NULL) {
        return KELP_MEMORY;
    }

    buffer->size = size;
    buffer->head = 0;
    buffer->tail = 0;
    return KELP_OK;
}

kelp_error_t ring_buffer_deinit(ring_buff_t* buffer) {
    free(buffer->buffer);
    buffer->buffer = NULL;
    buffer->head = 0;
    buffer->tail = 0;
    return KELP_OK;
}

bool ring_buffer_empty(ring_buff_t* buffer) {
    return buffer->head == buffer->tail;
}

bool ring_buffer_full(ring_buff_t* buffer) {
    return (buffer->tail + 1) % buffer->size == buffer->head;
}

kelp_error_t ring_buffer_pop(ring_buff_t* buffer, uint8_t* data) {
    if (buffer->head == buffer->tail) {
        return KELP_EMPTY;
    }

    *data = buffer->buffer[buffer->head];
    buffer->head = (buffer->head + 1) % buffer->size;
    return KELP_OK;
}

kelp_error_t ring_buffer_push(ring_buff_t* buffer, uint8_t data) {
    if ((buffer->tail + 1) % buffer->size == buffer->head) {
        return KELP_FULL;
    }

    buffer->buffer[buffer->tail] = data;
    buffer->tail = (buffer->tail + 1) % buffer->size;
    return KELP_OK;
}