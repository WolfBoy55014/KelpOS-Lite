//
// Created by wolfboy on 3/9/2026.
//

#include <stdio.h>
#include <string.h>

#include "scheduler.h"
#include "text_service.h"
#include "fishy_shell.h"
#include "hardware/gpio.h"
#include "hardware/uart.h"
#include "hardware/structs/io_bank0.h"

kelp_error_t shell_putc(uint8_t c) {
    if (c == '\n') {
        uart_putc(uart1, '\r');
    }
    uart_putc(uart1, c);
    return KELP_OK;
}

void kelp_task_shell(uint32_t pid, uint32_t* signals, char* args) {
    fishy_shell_t shell;
    fishy_term_t term;

    term.interface_type = FISHY_INTERFACE_SERIAL;
    term.serial_putchar = shell_putc;

    shell.force_ASCII = false;

    gpio_set_function(4, UART_FUNCSEL_NUM(uart1, 4));
    gpio_set_function(5, UART_FUNCSEL_NUM(uart1, 5));

    uart_init(uart1, 921600);

    fishy_shell_init(&shell, &term);

    task_request_stack(256);

    uint32_t l = 0;
    uint32_t width = 80;
    uint32_t height = 24;

    fishy_term_resize(shell.term, width, height);
    fishy_shell_clear(&shell);

    while (1) {
        if (l >= 100) {
            // check signals
            if (*signals & TASK_SIGTERM) {
                // fishy_shell_deinit(&shell);
                return;
            }

            l = 0;
        }

        fishy_shell_update(&shell);
        fishy_term_print(shell.term, u"\tLet’s say you want to control a whole bunch of stepper motors. You can use a multi-channel controller board, or whip something up with a microcontroller or two. Or, you could look at [Josh Rogan’s] design for a system of daisy chainable stepper motors that can all be controlled together. ", 289);
        fishy_term_printf(shell.term, "\nMy magic number: %lu\n", l);
        fishy_term_flush(shell.term);

        task_sleep_ms(100);

        l++;
    }
}
