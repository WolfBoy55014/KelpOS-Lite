//
// Created by wolfboy on 3/9/2026.
//

#ifndef KELPOS_LITE_SHELL_H
#define KELPOS_LITE_SHELL_H

#define KELP_SHELL_PID 300

#define FISHY_MAX_SHELLS 2

#define REASON_FISHY_REGISTER_IN 18182
#define REASON_FISHY_REGISTER_OUT 29811
#define REASON_FISHY_REGISTER_INOUT 8380

// see `kelp_uart_getchar()` for an example of the expected interface
#define REASON_FISHY_INPUT 56672

// see `kelp_uart_putstr()` for an example of the expected interface
#define REASON_FISHY_OUTPUT 50929

#include <stdint.h>

#include "error_codes.h"
#include "fishy_shell.h"
#include "fishy_term.h"

// TODO what if a driver disappears?
// I think that, if an input driver disappears, then we keep the shell running
// and add a new input when it becomes available.
// When an output disappears, the shell should stop and free.

typedef union {
    uint32_t value;
    struct {
        uint32_t type        : 4;
        uint32_t force_ascii : 4;
        uint32_t max_height  : 12;
        uint32_t max_width   : 12;
    };
} fishy_registration_packet_t;

kelp_error_t fishy_register_driver_in();

kelp_error_t fishy_register_driver_out(fishy_interface_type_t type, uint32_t max_height, uint32_t max_width, bool force_ascii);

kelp_error_t fishy_register_driver_in_out(fishy_interface_type_t type, uint32_t max_height, uint32_t max_width, bool force_ascii);

void kelp_task_shell(uint32_t pid, uint32_t* signals, char** argv, uint32_t argc);

#endif //KELPOS_LITE_SHELL_H