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

kelp_error_t command_callback_help(fishy_shell_t* shell, uint32_t argc, char** args) {

    fishy_command_t* command = shell->command_callback_list;
    while (command != NULL) {
        fishy_shell_printf(shell, "%s - %s\n", command->name, command->help);
        command = command->next;
    }

    return KELP_OK;
}

kelp_error_t command_callback_echo(fishy_shell_t* shell, uint32_t argc, char** args) {

    for (uint32_t i = 0; i < argc; i++) {
        fishy_shell_print(shell, args[i]);
        fishy_shell_putchar(shell, ' ');
    }

    fishy_shell_putchar(shell, '\n');
    return KELP_OK;
}

fishy_command_t command_help = {
    .name = "help",
    .callback = command_callback_help,
    .help = "Prints a list of available commands"
};

fishy_command_t command_echo = {
    .name = "echo",
    .callback = command_callback_echo,
    .help = "Prints the arguments to the terminal"
};

// TODO: Make fiSHy support putstr
kelp_error_t shell_putc(uint8_t c) {
    kelp_error_t error = KELP_OK;

    task_sleep_us(25);

    buffer[buffer_index++] = c;
    if (buffer_index >= sizeof(buffer) || c == '\n') {
        error = kelp_uart_putstr(buffer, buffer_index);
        buffer_index = 0;
    }

    return error;
}

kelp_error_t shell_getc(uint8_t* c) {
    return kelp_uart_getchar(c);
}

void kelp_task_shell(uint32_t pid, uint32_t* signals, char* args) {
    fishy_shell_t shell;
    fishy_term_t term;

    term.interface_type = FISHY_INTERFACE_SERIAL;
    term.serial_putchar = shell_putc;
    term.getchar = shell_getc;

    shell.force_ASCII = false;

    task_request_stack(512);

    fishy_shell_init(&shell, &term);

    fishy_register_command(&shell, &command_help);
    fishy_register_command(&shell, &command_echo);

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

        task_sleep_ms(10);

        l++;
    }
}
