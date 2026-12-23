//
// Created by wolfboy on 11/17/26.
//

#ifndef FISHY_SHELL_H
#define FISHY_SHELL_H
#include "error_codes.h"
#include "fishy_term.h"

typedef enum {
    FISHY_SHELL_STARTUP,
    FISHY_SHELL_CLEAR,
    FISHY_SHELL_PROMPT,
    FISHY_SHELL_EXECUTE,
    FISHY_SHELL_SUPPORT,
    FISHY_SHEL_CLEANUP
} fishy_shell_stage_t;

typedef struct {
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
} fishy_shell_t;

kelp_error_t fishy_shell_putchar(fishy_shell_t* shell, char16_t c);
kelp_error_t fishy_shell_print(fishy_shell_t* shell, char* str);
kelp_error_t fishy_shell_printf(fishy_shell_t* shell, char* format, ...);

kelp_error_t fishy_shell_init(fishy_shell_t* shell, fishy_term_t* term);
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