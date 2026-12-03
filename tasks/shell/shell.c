//
// Created by wolfboy on 3/9/2026.
//

#include <stdio.h>
#include <string.h>

#include "scheduler.h"
#include "fishy_shell.h"
#include "uart_driver.h"
#include "hardware/gpio.h"
#include "hardware/uart.h"
#include "hardware/structs/io_bank0.h"

static char buffer[64];
static uint32_t buffer_index = 0;

// TODO: Make fiSHy support putstr
kelp_error_t shell_putc(uint8_t c) {
    kelp_error_t error = KELP_OK;

    task_yield();

    buffer[buffer_index++] = c;
    if (buffer_index >= sizeof(buffer) || c == '\n') {
        error = kelp_uart_putstr(buffer, buffer_index);
        buffer_index = 0;
    }

    return error;
}

void kelp_task_shell(uint32_t pid, uint32_t* signals, char* args) {
    fishy_shell_t shell;
    fishy_term_t term;

    term.interface_type = FISHY_INTERFACE_SERIAL;
    term.serial_putchar = shell_putc;

    shell.force_ASCII = false;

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
