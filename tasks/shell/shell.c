//
// Created by wolfboy on 3/9/2026.
//

#include "shell.h"

#include <stdio.h>
#include <string.h>

#include "channel.h"
#include "com_channel_protocol.h"
#include "scheduler.h"
#include "fishy_shell.h"
#include "kernel_config.h"
#include "uart_driver.h"

static fishy_interface_t interfaces[FISHY_MAX_SHELLS];
static fishy_term_t terms[FISHY_MAX_SHELLS];
static fishy_shell_t shells[FISHY_MAX_SHELLS];

kelp_error_t command_callback_clear(fishy_shell_t* shell, uint32_t argc, char** args) {
    shell->stage = FISHY_SHELL_CLEAR;
    return KELP_OK;
}

kelp_error_t command_callback_help(fishy_shell_t* shell, uint32_t argc, char** args) {

    fishy_command_t* command = shell->command_callback_list;
    while (command != NULL) {
        fishy_shell_printf(shell, "%s - %s\n", command->name, command->help);
        command = command->next;
    }

    return KELP_OK;
}

kelp_error_t command_callback_echo(fishy_shell_t* shell, uint32_t argc, char** args) {
    fishy_shell_print(shell, args[0]);
    fishy_shell_putchar(shell, '\n');
    return KELP_OK;
}

fishy_command_t command_clear = {
    .name = "clear",
    .callback = command_callback_clear,
    .help = "Clears the terminal"
};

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

static fishy_command_t* commands[3] = {
    &command_clear,
    &command_help,
    &command_echo
};

kelp_error_t fishy_register_driver_in() {
    uint16_t channel_id = 0;
    kelp_error_t error = com_channel_request_blocking(KELP_SHELL_PID, true, &channel_id);
    KELP_RETURN_ON_ERROR(error);

    error = com_send_request_blocking(channel_id, REASON_FISHY_REGISTER_IN);
    KELP_RETURN_ON_ERROR(error);

    return KELP_OK;
}

kelp_error_t fishy_register_driver_out(fishy_interface_type_t type, uint32_t max_height, uint32_t max_width, bool force_ascii) {
    fishy_registration_packet_t packet;

    packet.type = type;
    packet.force_ascii = force_ascii;
    packet.max_height = max_height;
    packet.max_width = max_width;

    uint16_t channel_id = 0;
    kelp_error_t error = com_channel_request_blocking(KELP_SHELL_PID, true, &channel_id);
    KELP_RETURN_ON_ERROR(error);

    error = com_send_uint32_blocking(channel_id, packet.value, REASON_FISHY_REGISTER_OUT);
    KELP_RETURN_ON_ERROR(error);

    return KELP_OK;
}

kelp_error_t fishy_register_driver_in_out(fishy_interface_type_t type, uint32_t max_height, uint32_t max_width, bool force_ascii) {
    fishy_registration_packet_t packet;

    packet.type = type;
    packet.force_ascii = force_ascii;
    packet.max_height = max_height;
    packet.max_width = max_width;

    uint16_t channel_id = 0;
    kelp_error_t error = com_channel_request_blocking(KELP_SHELL_PID, true, &channel_id);
    KELP_RETURN_ON_ERROR(error);

    error = com_send_uint32_blocking(channel_id, packet.value, REASON_FISHY_REGISTER_INOUT);
    KELP_RETURN_ON_ERROR(error);

    return KELP_OK;
}

static void handle_driver_registration(uint32_t pid, uint32_t data, bool in, bool out) {
    fishy_interface_t* interface = NULL;
    uint16_t i = 0;

    fishy_registration_packet_t packet;

    packet.value = data;

    for (; i < FISHY_MAX_SHELLS; i++) {
        interface = &interfaces[i];

        if (in && out) {
            if (interface->in_pid == 0 && interface->out_pid == 0) {
                interface->in_pid = pid;
                interface->out_pid = pid;

                shells[i].force_ASCII = packet.force_ascii;
                interface->type = packet.type;
                interface->max_width = packet.max_width;
                interface->max_height = packet.max_height;
                break;
            }
            continue; // do not split drivers
        }

        if (in && interface->in_pid == 0) {
            interface->in_pid = pid;
            return;
        }
        if (out && interface->out_pid == 0) {
            interface->out_pid = pid;

            shells[i].force_ASCII = packet.force_ascii;
            interface->type = packet.type;
            interface->max_width = packet.max_width;
            interface->max_height = packet.max_height;
            break;
        }
    }

    if (interface->in_pid && interface->out_pid) {
        if (!interface->in_use) {
            if (fishy_term_init(&terms[i], interface) != KELP_OK)
                return;
            if (fishy_shell_init(&shells[i], &terms[i]) != KELP_OK)
                return;
            fishy_term_resize(&terms[i], interface->max_width, interface->max_height);

            for (uint32_t j = 0; j < count_of(commands); j++) {
                fishy_register_command(&shells[i], commands[j]);
            }

            interface->in_use = true;
        }
    }

    // TODO either detect if a driver no longer exists, or have a way for a driver to de-register
    // then the instance can either be stopped or allowed to continue, depending on which driver stopped.
}

void kelp_task_shell(uint32_t pid, uint32_t* signals, char** argv, uint32_t argc) {
    uint32_t l = 0;

    // zero values that need to be zero
    for (uint32_t i = 0; i < FISHY_MAX_SHELLS; i++) {
        fishy_interface_clear(&interfaces[i]);
        shells[i].running = false;
    }

    while (1) {
        if (l >= 100) {
            // check signals
            if (*signals & TASK_SIGTERM) {
                // TODO deinit shells
                return;
            }

            l = 0;
        }

        for (uint32_t i = 0; i < FISHY_MAX_SHELLS; i++) {
            if (shells[i].running) {
                fishy_shell_update(&shells[i]);
            }
        }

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

                    case COM_TYPE_REQ: {
                        // get the reason
                        uint16_t reason = 0;

                        error = com_get_request(channel_id, &reason);
                        if (error != KELP_OK) {
                            continue;
                        }

                        if (reason == REASON_FISHY_REGISTER_IN) {
                            handle_driver_registration(get_channel_partner_pid(channel_id), FISHY_INTERFACE_SERIAL, true, false);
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

                        switch (reason) {
                            case REASON_FISHY_REGISTER_OUT:
                                handle_driver_registration(get_channel_partner_pid(channel_id), data, false, true);
                                break;
                            case REASON_FISHY_REGISTER_INOUT:
                                handle_driver_registration(get_channel_partner_pid(channel_id), data, true, true);
                                break;
                            default: break;
                        }
                    }
                    break;
                }
            }
        }

        l++;

        task_sleep_ms(10);
    }
}
