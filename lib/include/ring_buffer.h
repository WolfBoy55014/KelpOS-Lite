//
// Created by wolfboy on 11/26/26.
//

#ifndef KELPOS_LITE_RING_BUFFER_H
#define KELPOS_LITE_RING_BUFFER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t* buffer;
    uint32_t size;
    uint16_t head;
    uint16_t tail;
} ring_buff_t;

kelp_error_t ring_buffer_init(ring_buff_t* buffer, uint32_t size);

kelp_error_t ring_buffer_deinit(ring_buff_t* buffer);

bool ring_buffer_empty(ring_buff_t* buffer);

bool ring_buffer_full(ring_buff_t* buffer);

kelp_error_t ring_buffer_pop(ring_buff_t* buffer, uint8_t* data);

kelp_error_t ring_buffer_push(ring_buff_t* buffer, uint8_t data);

#endif //KELPOS_LITE_RING_BUFFER_H
