//
// Created by wolfboy on 3/9/2026.
//

#ifndef KELPOS_LITE_SERIAL_H
#define KELPOS_LITE_SERIAL_H

#include <stdio.h>

#include "error_codes.h"
#include "pico/stdlib.h"

#define UART_DRIVER_PID 101

#define REASON_SERIAL_PUTCHAR 16873
#define REASON_SERIAL_PUTSTR 50929
#define REASON_SERIAL_GETCHAR 56672
#define REASON_SERIAL_GETSTR 55114

void kelp_uart_driver(uint32_t pid, uint32_t* signals, char** argv, uint32_t argc);

kelp_error_t kelp_uart_putchar(char c);

kelp_error_t kelp_uart_putstr(char* str, uint32_t len);

kelp_error_t kelp_uart_getchar(char* c);

kelp_error_t kelp_uart_getstr(char* str, uint32_t max_len, uint32_t* num_read);

#endif //KELPOS_LITE_SERIAL_H