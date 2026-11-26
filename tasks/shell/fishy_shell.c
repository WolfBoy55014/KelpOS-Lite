//
// Created by wolfboy on 11/21/26.
//

#include "fishy_shell.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "error_codes.h"
#include "scheduler_internal.h"
#include "hardware/gpio.h"

static kelp_error_t print_progress_bar(fishy_shell_t* shell, uint32_t size, uint16_t current, uint16_t total) {
    fishy_term_t* term = shell->term;

    uint32_t bar_length = size - 6;
    float ratio = (float) current / total;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    char16_t block_chars[10] = {u'█', u'▏', u'▎', u'▍', u'▌', u'▋', u'▊', u'▉', u'┃', u'┃'};

    if (shell->force_ASCII) {
        block_chars[0] = u'=';
        block_chars[1] = u'-';
        block_chars[2] = u'-';
        block_chars[3] = u'-';
        block_chars[4] = u'-';
        block_chars[5] = u'=';
        block_chars[6] = u'=';
        block_chars[7] = u'=';
        block_chars[8] = u'[';
        block_chars[9] = u']';
    }

    uint32_t total_eighths = lround(bar_length * ratio * 8);
    uint32_t full_blocks = total_eighths / 8;
    uint32_t partial_block = total_eighths % 8;

    // Look like this: 13%[====              ] or make it more granular with █ 	▉ 	▊ 	▋ 	▌ 	▍ 	▎ 	▏ block characters

    uint32_t percentage = lround(ratio * 100);
    fishy_term_putchar(term, (uint8_t)(percentage / 100) + 48);
    fishy_term_putchar(term, (uint8_t)((percentage / 10) % 10) + 48);
    fishy_term_putchar(term, (uint8_t)((percentage % 10)) + 48);

    fishy_term_putchar(term, u'%');

    fishy_term_putchar(term, block_chars[8]);

    for (uint32_t i = 0; i < bar_length; i++) {
        if (i < full_blocks) {
            fishy_term_putchar(term, block_chars[0]);
        }
        else if (i == full_blocks && partial_block > 0) {
            fishy_term_putchar(term, block_chars[partial_block]);
        } else {
            fishy_term_putchar(term, u' ');
        }
    }

    fishy_term_putchar(term, block_chars[9]);

    return KELP_OK;
}

static kelp_error_t print_footer(fishy_shell_t* shell) {
    fishy_term_t* term = shell->term;

    uint32_t height = term->height - 2;
    fishy_term_move(term, 1, height);

    print_progress_bar(shell, 16, get_core_usage(0), 100);
    fishy_term_putchar(term, u' ');
    print_progress_bar(shell, 16, get_core_usage(1), 100);

    return KELP_OK;
}

kelp_error_t fishy_shell_init(fishy_shell_t* shell, fishy_term_t* term) {
    FAIL_IF_NULL(shell);
    FAIL_IF_NULL(term);

    shell->term = term;
    fishy_term_init(term);

    fishy_shell_clear(shell);

    return KELP_OK;
}

kelp_error_t fishy_shell_update(fishy_shell_t* shell) {
    print_footer(shell);
    fishy_term_flush(shell->term);
    return KELP_OK;
}

kelp_error_t fishy_shell_clear(fishy_shell_t* shell) {
    FAIL_IF_NULL(shell);
    FAIL_IF_NULL(shell->term);

    fishy_term_t* term = shell->term;

    char16_t char_map[9] = {u'╔', u'╗', u'║', u'═', u'╚', u'╝', u'╟', u'╢', u'─'};

    if (shell->force_ASCII) {
        char_map[0] = u'+';
        char_map[1] = u'+';
        char_map[2] = u'|';
        char_map[3] = u'-';
        char_map[4] = u'+';
        char_map[5] = u'+';
        char_map[6] = u'+';
        char_map[7] = u'+';
        char_map[8] = u'-';
    }

    fishy_term_move(term, 0, 0);
    fishy_term_putchar(term, char_map[0]);
    for (uint32_t i = 1; i < term->width - 1; i++) {
        fishy_term_putchar(term, char_map[3]);
    }
    fishy_term_putchar(term, char_map[1]);

    for (uint32_t i = 1; i < term->height - 1; i++) {
        if (i == term->height - 3) {
            fishy_term_putchar(term, char_map[6]);
            for (uint32_t j = 1; j < term->width - 1; j++) {
                fishy_term_putchar(term, char_map[8]);
            }
            fishy_term_putchar(term, char_map[7]);
            continue;
        }

        fishy_term_putchar(term, char_map[2]);
        for (uint32_t j = 1; j < term->width - 1; j++) {
            fishy_term_putchar(term, u' ');
        }
        fishy_term_putchar(term, char_map[2]);
    }

    fishy_term_move(term, 0, term->height - 1);
    fishy_term_putchar(term, char_map[4]);
    for (uint32_t i = 1; i < term->width - 1; i++) {
        fishy_term_putchar(term, char_map[3]);
    }
    fishy_term_putchar(term, char_map[5]);

    print_footer(shell);

    fishy_term_flush(term);

    return KELP_OK;
}
