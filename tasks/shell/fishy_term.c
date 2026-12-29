//
// Created by wolfboy on 11/21/26.
//

#include "error_codes.h"
#include "fishy_term.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "channel.h"
#include "com_channel_protocol.h"
#include "scheduler.h"
#include "shell.h"
#include "hardware/gpio.h"

kelp_error_t serial_putchar(fishy_interface_t* interface, char c) {
    kelp_error_t error;

    task_sleep_us(25);

    interface->out_buffer[interface->out_buffer_index++] = c;
    if (interface->out_buffer_index < sizeof(interface->out_buffer) && c != '\n') {
        return KELP_OK;
    }

    uint32_t len = interface->out_buffer_index;
    interface->out_buffer_index = 0;

    uint16_t channel_id = 0;
    error = com_channel_request_blocking(interface->out_pid, true, &channel_id);
    KELP_RETURN_ON_ERROR(error);

    error = com_send_char_array_blocking(channel_id, interface->out_buffer, len, REASON_FISHY_OUTPUT);
    KELP_RETURN_ON_ERROR(error);

    return KELP_OK;
}

kelp_error_t serial_getchar(fishy_interface_t* interface, char* c) {
    uint16_t channel_id = 0;
    kelp_error_t error = com_channel_request_blocking(interface->in_pid, true, &channel_id);
    KELP_RETURN_ON_ERROR(error);

    error = com_send_request_blocking(channel_id, REASON_FISHY_INPUT);
    KELP_RETURN_ON_ERROR(error);

    kelp_error_t service_error;
    error = com_check_for_error_blocking(channel_id, &service_error);
    KELP_RETURN_ON_ERROR(error);
    KELP_RETURN_ON_ERROR(service_error);

    uint16_t reason;
    error = com_get_char_blocking(channel_id, c, &reason);
    KELP_RETURN_ON_ERROR(error);

    if (reason != REASON_FISHY_INPUT) {
        return KELP_WRONG_REASON;
    }

    return KELP_OK;
}

static void move_start_next_row(fishy_term_t* term) {
    // determine which row we are in
    uint32_t row = term->cursor_pose / term->width;
    row++;

    // set cursor to start of next row
    term->cursor_pose = row * term->width;
}

char16_t utf8_to_char16(const char** utf8) {
    const uint8_t* s = (const uint8_t *) (*utf8);
    if (!*s) return 0;

    if (s[0] <= 0x7F) {
        *utf8 += 1;
        return s[0];
    }
    if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
        *utf8 += 2;
        return ((s[0] & 0x1F) << 6) | (s[1] & 0x3F);
    }
    if ((s[0] & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        *utf8 += 3;
        return ((s[0] & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
    }

    *utf8 += 1; // invalid sequence
    return 0xFFFD;
}

static void char16_t_to_utf8(char16_t ch, uint8_t* utf8, uint32_t* len) {
    uint32_t l = 0;

    if (ch <= 0x7F) {
        utf8[l++] = (uint8_t) ch;
    } else if (ch <= 0x7FF) {
        utf8[l++] = (uint8_t) (0xC0 | ((ch >> 6) & 0x1F));
        utf8[l++] = (uint8_t) (0x80 | (ch & 0x3F));
    } else {
        utf8[l++] = (uint8_t) (0xE0 | ((ch >> 12) & 0x0F));
        utf8[l++] = (uint8_t) (0x80 | ((ch >> 6) & 0x3F));
        utf8[l++] = (uint8_t) (0x80 | (ch & 0x3F));
    }

    *len = l;
}

static void put_char(fishy_term_t* term, char16_t c) {
    switch (c) {
        case u'\0':
            break;
        case u'\n':
            move_start_next_row(term);
            break;
        case u'\r':
            term->cursor_pose = term->cursor_pose - (term->cursor_pose % term->width);
            break;
        case u'\t':
            // two spaced per tab
            term->buffer[term->cursor_pose++] = u' ';
            term->buffer[term->cursor_pose++] = u' ';
            break;
        case u'\b':
            if (term->cursor_pose > 0) {
                term->cursor_pose--;
            }
            break;
        default:
            term->buffer[term->cursor_pose++] = c;
            break;
    }
    if (term->cursor_pose >= term->buffer_size) {
        term->cursor_pose = term->buffer_size - 1;
    }
}

static uint32_t hash_row(fishy_term_t* term, uint32_t row) {
    uint32_t hash = 0;
    uint32_t* row_buffer = (uint32_t*)&term->buffer[row * term->width];
    for (uint32_t i = 0; i < term->width / 2; i++) {
        hash = (hash * 31) + row_buffer[i];
    }
    return hash;
}

static kelp_error_t set_size(fishy_term_t* term, uint32_t width, uint32_t height) {
    FAIL_IF_NULL(term);

    if (width < 20 || height < 6) {
        return KELP_TOO_SMALL;
    }

    if (width % 2 != 0 || height % 2 != 0) {
        return KELP_PROTOCOL;
    }

    term->width = width;
    term->height = height;

    if (term->buffer != NULL) {
        free(term->buffer);
    }

    if (term->hash_buffer != NULL) {
        free(term->hash_buffer);
    }

    // align buffer to 32 bytes to optimize hashing
    uint32_t buffer_size = width * height;
    term->buffer = (char16_t*)aligned_alloc(32, buffer_size * sizeof(char16_t));
    if (!term->buffer) {
        return KELP_MEMORY;
    }

    term->hash_buffer = (uint32_t*)aligned_alloc(32, height * sizeof(uint32_t));
    if (!term->hash_buffer) {
        free(term->buffer);
        return KELP_MEMORY;
    }

    term->buffer_size = buffer_size;
    term->cursor_pose = 0;

    for (uint32_t i = 0; i < term->buffer_size; i++) {
        term->buffer[i] = 0x0020; // [SPACE]
    }

    FISHY_DEBUG("Resized terminal to %lux%lu", width, height);

    return KELP_OK;
}

kelp_error_t fishy_interface_clear(fishy_interface_t* interface) {
    interface->in_use = false;
    interface->in_pid = 0;
    interface->out_pid = 0;
    interface->out_buffer_index = 0;
    return KELP_OK;
}

kelp_error_t fishy_term_init(fishy_term_t* term, fishy_interface_t* interface) {
    FAIL_IF_NULL(term);

    FISHY_DEBUG("Initializing fiSHy terminal!");

    term->buffer = NULL;
    term->hash_buffer = NULL;
    term->printf_buffer_size = 512;
    term->printf_buffer = malloc(term->printf_buffer_size);
    term->current_line = 0;
    term->interface = interface;
    term->interface->in_use = true;
    term->interface->out_buffer_index = 0;

    if (!term->printf_buffer) {
        return KELP_MEMORY;
    }

    return set_size(term, 80, 24);
}

kelp_error_t fishy_term_deinit(fishy_term_t* term) {
    FAIL_IF_NULL(term);

    free(term->buffer);
    free(term->hash_buffer);
    free(term->printf_buffer);

    term->buffer = NULL;
    term->hash_buffer = NULL;
    term->printf_buffer = NULL;

    return KELP_OK;
}

kelp_error_t fishy_term_resize(fishy_term_t* term, uint32_t width, uint32_t height) {
    return set_size(term, width, height);
}

kelp_error_t fishy_term_move(fishy_term_t* term, uint32_t x, uint32_t y) {
    FAIL_IF_NULL(term);

    if (x >= term->width || y >= term->height) {
        return KELP_PROTOCOL;
    }

    term->cursor_pose = x + y * term->width;
    return KELP_OK;
}

kelp_error_t fishy_term_flush(fishy_term_t* term) {
    FAIL_IF_NULL(term);
    fishy_interface_t* interface = term->interface;

    if (interface->type == FISHY_INTERFACE_SERIAL) {

        for (uint32_t y = 0; y < term->height; y++) {

            uint32_t current_row_hash = hash_row(term, y);
            if (current_row_hash != term->hash_buffer[y]) {
                // move to line
                while (term->current_line > y) {
                    serial_putchar(interface, 0x1B);
                    serial_putchar(interface, 0x4D); // go up one line
                    term->current_line--;
                }
                while (term->current_line < y) {
                    serial_putchar(interface, '\r');
                    serial_putchar(interface, '\n');
                    term->current_line++;
                }

                term->hash_buffer[y] = current_row_hash;

                for (uint32_t x = 0; x < term->width; x++) {
                    uint8_t utf8[3];
                    uint32_t len;
                    char16_t_to_utf8(term->buffer[y * term->width + x], utf8, &len);
                    for (uint32_t k = 0; k < len; k++) {
                        serial_putchar(interface, utf8[k]);
                    }
                }
                serial_putchar(interface, '\r');
                serial_putchar(interface, '\n');
                term->current_line++;
            }
        }
    }

    term->cursor_pose = 0;
    return KELP_OK;
}

kelp_error_t fishy_term_putchar(fishy_term_t* term, char16_t c) {
    FAIL_IF_NULL(term);

    put_char(term, c);

    return KELP_OK;
}

kelp_error_t fishy_term_move_putchar(fishy_term_t* term, char16_t c, uint32_t x, uint32_t y) {
    FAIL_IF_NULL(term);

    kelp_error_t error = fishy_term_move(term, x, y);
    KELP_RETURN_ON_ERROR(error);
    error = fishy_term_putchar(term, c);
    return error;
}

kelp_error_t fishy_term_getchar(fishy_term_t* term, char16_t* c, uint32_t x, uint32_t y) {
    FAIL_IF_NULL(term);

    *c = term->buffer[y * term->width + x];
    return KELP_OK;
}

kelp_error_t fishy_term_print(fishy_term_t* term, char16_t* str, uint32_t len) {
    FAIL_IF_NULL(term);

    // TODO: don't split in middle of word

    for (uint32_t i = 0; i < len; i++) {
        if (term->cursor_pose + i >= term->buffer_size) {
            break;
        }

        put_char(term, str[i]);
    }

    return KELP_OK;
}

kelp_error_t fishy_term_printf(fishy_term_t* term, char* format, ...) {
    va_list args;

    char* str = term->printf_buffer;

    va_start(args, format);
    int32_t length = vsnprintf(str, term->printf_buffer_size, format, args);
    va_end(args);

    if (length > 0) {
        const char* s = str;
        for (uint32_t i = 0; i < length; i++) {
            char16_t c = utf8_to_char16(&s);
            put_char(term, c);
        }
    }

    return KELP_OK;
}
