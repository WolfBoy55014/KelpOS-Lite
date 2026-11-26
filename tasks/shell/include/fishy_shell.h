//
// Created by wolfboy on 11/17/26.
//

#ifndef FISHY_SHELL_H
#define FISHY_SHELL_H
#include "error_codes.h"
#include "fishy_term.h"

typedef struct {
    fishy_term_t* term;
    bool use_color;
    bool force_ASCII;
} fishy_shell_t;

kelp_error_t fishy_printf(const char* format, ...);
kelp_error_t fishy_print(char* str, uint32_t len);

kelp_error_t fishy_shell_init(fishy_shell_t* shell, fishy_term_t* term);
kelp_error_t fishy_shell_update(fishy_shell_t* shell);
kelp_error_t fishy_shell_deinit(fishy_shell_t* shell);

kelp_error_t fishy_shell_clear(fishy_shell_t* shell);

#endif //FISHY_SHELL_H
