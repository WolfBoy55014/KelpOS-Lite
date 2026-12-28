//
// Created by wolfboy on 3/9/2026.
//

#include "include/uart_driver.h"

#include "channel.h"
#include "com_channel_protocol.h"
#include "kernel_config.h"
#include "ring_buffer.h"
#include "scheduler.h"
#include "shell.h"
#include "hardware/sync.h"

// TODO: Resurrect the serial service
// Make it like the block service. The serial service notifies the shell when new interfaces are enabled
// Tasks can request the pids of enabled serial interfaces and talk directly to them

static ring_buff_t inbound_buffer;
static ring_buff_t outbound_buffer;

static const uint32_t UART_BUFFER_SIZE = 128;

kelp_error_t kelp_uart_putchar(char c) {
    uint16_t channel_id = 0;
    kelp_error_t error = com_channel_request_blocking(UART_DRIVER_PID, true, &channel_id);
    KELP_RETURN_ON_ERROR(error);

    error = com_send_char_blocking(channel_id, c, REASON_SERIAL_PUTCHAR);
    KELP_RETURN_ON_ERROR(error);

    return KELP_OK;
}

kelp_error_t kelp_uart_putstr(char* str, uint32_t len) {
    uint16_t channel_id = 0;
    kelp_error_t error = com_channel_request_blocking(UART_DRIVER_PID, true, &channel_id);
    KELP_RETURN_ON_ERROR(error);

    error = com_send_char_array_blocking(channel_id, str, len, REASON_SERIAL_PUTSTR);
    KELP_RETURN_ON_ERROR(error);

    return KELP_OK;
}

kelp_error_t kelp_uart_getchar(char* c) {
    uint16_t channel_id = 0;
    kelp_error_t error = com_channel_request_blocking(UART_DRIVER_PID, true, &channel_id);
    KELP_RETURN_ON_ERROR(error);

    error = com_send_request_blocking(channel_id, REASON_SERIAL_GETCHAR);
    KELP_RETURN_ON_ERROR(error);

    kelp_error_t service_error;
    error = com_check_for_error_blocking(channel_id, &service_error);
    KELP_RETURN_ON_ERROR(error);
    KELP_RETURN_ON_ERROR(service_error);

    uint16_t reason;
    error = com_get_char_blocking(channel_id, c, &reason);
    KELP_RETURN_ON_ERROR(error);

    if (reason != REASON_SERIAL_GETCHAR) {
        return KELP_WRONG_REASON;
    }

    return KELP_OK;
}

kelp_error_t kelp_uart_getstr(char* str, uint32_t max_len, uint32_t* num_read) {
    uint16_t channel_id = 0;
    kelp_error_t error = com_channel_request_blocking(UART_DRIVER_PID, true, &channel_id);
    KELP_RETURN_ON_ERROR(error);

    error = com_send_request_blocking(channel_id, REASON_SERIAL_GETSTR);
    KELP_RETURN_ON_ERROR(error);

    kelp_error_t service_error;
    error = com_check_for_error_blocking(channel_id, &service_error);
    KELP_RETURN_ON_ERROR(error);
    KELP_RETURN_ON_ERROR(service_error);

    uint16_t reason;
    error = com_get_char_array_blocking(channel_id, str, max_len, num_read, &reason);
    KELP_RETURN_ON_ERROR(error);

    if (reason != REASON_SERIAL_GETSTR) {
        return KELP_WRONG_REASON;
    }

    return KELP_OK;
}

static void handle_kelp_uart_putchar(char c) {
    ring_buffer_push(&outbound_buffer, c);
}

static void handle_kelp_uart_putstr(char* str, uint32_t size) {
    kelp_error_t error;
    for (uint32_t i = 0; i < size; i++) {
        error = ring_buffer_push(&outbound_buffer, str[i]);
        if (error != KELP_OK) {
            return;
        }
    }
}

static kelp_error_t handle_kelp_uart_getchar(uint16_t channel_id) {
    uint8_t c;
    kelp_error_t error = ring_buffer_pop(&inbound_buffer, &c);
    KELP_RETURN_ON_ERROR(error);

    return com_send_char_blocking(channel_id, c, REASON_SERIAL_GETCHAR);
}

static kelp_error_t handle_kelp_uart_getstr(uint16_t channel_id, uint32_t size) {
    char str[UART_BUFFER_SIZE];
    uint32_t bytes_read = 0;

    for (; bytes_read < size; bytes_read++) {
        kelp_error_t error = ring_buffer_pop(&inbound_buffer, (uint8_t*)&str[bytes_read]);
        if (error != KELP_OK) {
            break;
        }
    }

    return com_send_char_array_blocking(channel_id, str, size, REASON_SERIAL_GETSTR);
}

void kelp_uart_driver(uint32_t pid, uint32_t* signals, char* args) {
    task_request_stack(256);

    gpio_set_function(4, UART_FUNCSEL_NUM(uart1, 4));
    gpio_set_function(5, UART_FUNCSEL_NUM(uart1, 5));

    uart_init(uart1, 576000);

    kelp_error_t error = ring_buffer_init(&inbound_buffer, UART_BUFFER_SIZE);
    if (error != KELP_OK) {
        return;
    }

    error = ring_buffer_init(&outbound_buffer, UART_BUFFER_SIZE);
    if (error != KELP_OK) {
        return;
    }

    uint32_t l = 0;

    bool registered_with_fishy = false;

    while (1) {
        if (l >= 100) {
            // check signals
            if (*signals & TASK_SIGTERM) {
                ring_buffer_deinit(&inbound_buffer);
                ring_buffer_deinit(&outbound_buffer);
                uart_deinit(uart1);
                return;
            }

            l = 0;
        }

        uint32_t irqs = save_and_disable_interrupts();
        // check for outbound characters
        while (!ring_buffer_empty(&outbound_buffer)) {
            uint8_t c;
            ring_buffer_pop(&outbound_buffer, &c);

            if (c == '\n') {
                uart_putc_raw(uart1, '\r');
            }

            uart_putc_raw(uart1, c);
            restore_interrupts(irqs);
        }

        // check for inbound characters
        while (uart_is_readable(uart1)) {
            uint8_t c = uart_getc(uart1);

            ring_buffer_push(&inbound_buffer, c);

            if (!registered_with_fishy) {
                fishy_register_driver_in_out(FISHY_INTERFACE_SERIAL, 80, 24, false);
                registered_with_fishy = true;
            }
        }
        restore_interrupts(irqs);

        // get connected channels
        uint16_t channel_ids[NUM_CHANNELS];
        uint16_t num_connected = 0;
        kelp_error_t error = get_connected_channels(channel_ids, &num_connected, NUM_CHANNELS);

        if (error != KELP_OK) {
            continue;
        }

        // check for messages
        for (uint32_t c = 0; c < num_connected; c++) {
            uint16_t channel_id = channel_ids[c];

            // can we read from this channel?
            if (is_channel_ready_to_read(channel_id)) {
                uint8_t content_type = 0;
                error = com_channel_peek(channel_id, &content_type);
                if (error != KELP_OK) {
                    continue;
                }

                switch (content_type) {
                    case COM_TYPE_STR_I: {
                        // get the reason
                        uint16_t reason = 0;

                        const uint32_t max_size = 64;
                        char data[max_size];
                        uint32_t size;

                        error = com_get_char_array(channel_id, data, max_size, &size, &reason);
                        if (error != KELP_OK) {
                            continue;
                        }

                        if (reason == REASON_SERIAL_PUTSTR) {
                            handle_kelp_uart_putstr(data, size);
                        }
                    }
                    break;

                    case COM_TYPE_CHAR: {
                        // get the reason
                        uint16_t reason = 0;

                        char data;

                        error = com_get_char(channel_id, &data, &reason);
                        if (error != KELP_OK) {
                            continue;
                        }

                        if (reason == REASON_SERIAL_PUTCHAR) {
                            handle_kelp_uart_putchar(data);
                        }
                    }
                    break;

                    case COM_TYPE_UINT32: {
                        // get the reason
                        uint16_t reason = 0;

                        uint32_t data;

                        error = com_get_uint32(channel_id, &data, &reason);
                        if (error != KELP_OK) {
                            continue;
                        }

                        if (reason == REASON_SERIAL_GETSTR) {
                            handle_kelp_uart_getstr(channel_id, data);
                        }
                    }
                    break;

                    case COM_TYPE_REQ: {
                        // get the reason
                        uint16_t reason = 0;

                        error = com_get_request(channel_id, &reason);
                        if (error != KELP_OK) {
                            continue;
                        }

                        if (reason == REASON_SERIAL_GETCHAR) {
                            error = handle_kelp_uart_getchar(channel_id);
                            com_send_error_blocking(channel_id, error);
                        }
                    }
                    break;
                }
            }
        }

        l++;

        task_sleep_ms(1);
    }
}
