//
// Created by wolfboy on 11/17/26.
//

#ifndef FISHY_SHELL_H
#define FISHY_SHELL_H
#include "error_codes.h"
#include "fishy_term.h"
#include "scheduler.h"

typedef struct fishy_shell fishy_shell_t;
typedef struct fishy_command fishy_command_t;
typedef kelp_error_t (*fishy_command_callback_fn)(fishy_shell_t*, uint32_t argc, char** args);

struct fishy_command {
    const char* name;
    fishy_command_callback_fn callback;
    task_function_t* task;
    uint32_t pid;
    uint8_t priority;
    const char* help;
    fishy_command_t* next;
};

typedef enum {
    FISHY_SHELL_STARTUP,
    FISHY_SHELL_CLEAR,
    FISHY_SHELL_PROMPT,
    FISHY_SHELL_EXECUTE,
    FISHY_SHELL_SUPPORT,
    FISHY_SHEL_CLEANUP
} fishy_shell_stage_t;

struct fishy_shell {
    bool running;
    fishy_term_t* term;
    bool force_ASCII;
    bool needs_update;
    fishy_shell_stage_t stage;
    uint32_t ticks;
    char16_t char_map[19];
    char prompt[128];
    uint32_t prompt_size;
    uint32_t prompt_cursor;
    uint32_t prompt_scroll;
    uint32_t output_row;
    uint32_t output_column;
    uint8_t esc_state;
    fishy_command_t* command_callback_list;
};

kelp_error_t fishy_shell_putchar(fishy_shell_t* shell, char16_t c);
kelp_error_t fishy_shell_print(fishy_shell_t* shell, char* str);
kelp_error_t fishy_shell_printf(fishy_shell_t* shell, char* format, ...);

kelp_error_t fishy_shell_init(fishy_shell_t* shell, fishy_term_t* term);
kelp_error_t fishy_register_command(fishy_shell_t* shell, fishy_command_t* command);
kelp_error_t fishy_shell_update(fishy_shell_t* shell);
kelp_error_t fishy_shell_deinit(fishy_shell_t* shell);

kelp_error_t fishy_shell_clear(fishy_shell_t* shell);

#endif //FISHY_SHELL_H

// TODO remove
/**
*
*      _____ _____ __    _____        _____ _____
*     |  |  |   __|  |  |  _  |      |     |   __|
*     |    -|   __|  |__|   __|      |  |  |__   |
*     |__|__|_____|_____|__|   _____ |_____|_____|
**/