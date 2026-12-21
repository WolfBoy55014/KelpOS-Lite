//
// Created by wolfboy on 11/21/26.
//

#include "fishy_shell.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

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

    // TODO can't have static variables
    static uint8_t frame = 0;

    uint32_t height = term->height - 2;
    fishy_term_move(term, 2, height);

    uint16_t* bubble_frames[4];
    if (!shell->force_ASCII) {
        bubble_frames[0] = u"°⸰∘";
        bubble_frames[1] = u"⸰°⸰";
        bubble_frames[2] = u"∘⸰°";
        bubble_frames[3] = u"⸰∘⸰";
    } else {
        bubble_frames[0] = u"O*o";
        bubble_frames[1] = u"*O*";
        bubble_frames[2] = u"o*O";
        bubble_frames[3] = u"*o*";
    }

    fishy_term_print(term, u"><>", 3);
    fishy_term_print(term, bubble_frames[frame], 3);

    fishy_term_move(term, term->width / 2 - 7, height);
    fishy_term_print(term, u"kelp_OS_ 0.1", 12);

    fishy_term_move(term, term->width - 19, height);
    print_progress_bar(shell, 8, get_core_usage(0), 100);
    fishy_term_putchar(term, u' ');
    print_progress_bar(shell, 8, get_core_usage(1), 100);

    frame = (frame + 1) % 4;
    return KELP_OK;
}

static kelp_error_t clear_and_reset_input(fishy_shell_t* shell) {
    memset(shell->input, '\0', sizeof(shell->input));
    shell->input_size = 0;

    return KELP_OK;
}

static void increment_cursor_dodge_border(fishy_shell_t* shell, int32_t steps) {
    uint32_t iterations = abs(steps);
    int32_t sign = steps >= 0 ? 1 : -1;
    uint32_t initial_row = shell->term->cursor_pose / shell->term->width;

    int64_t cursor_pose = shell->term->cursor_pose;

    while (iterations--) {
        cursor_pose += sign;

        uint32_t pos_in_row = cursor_pose % shell->term->width;
        if (sign > 0) {
            if (pos_in_row == 0)                        cursor_pose++;
            if (pos_in_row == shell->term->width - 1)   cursor_pose += 2;
        } else {
            if (pos_in_row == 0)                        cursor_pose -= 2;
            if (pos_in_row == shell->term->width - 1)   cursor_pose--;;
        }

        if (cursor_pose < 0) {
            cursor_pose = 0;
            break;
        }
        if (cursor_pose >= shell->term->buffer_size) {
            cursor_pose = shell->term->buffer_size - 1;
            break;
        }
    }

    shell->term->cursor_pose = (uint32_t)cursor_pose;
}

static void move_start_next_row(fishy_term_t* term) {
    // determine which row we are in
    uint32_t row = term->cursor_pose / term->width;
    row++;

    // set cursor to start of next row
    term->cursor_pose = (row * term->width) + 1;
}

static void put_char(fishy_shell_t* shell, char16_t c) {
    fishy_term_t* term = shell->term;

    switch (c) {
        case u'\0':
            break;
        case u'\n':
            move_start_next_row(term);
            break;
        case u'\r':
            term->cursor_pose = term->cursor_pose - (term->cursor_pose % term->width) + 1;
            break;
        case u'\t':
            // two spaced per tab
            term->buffer[term->cursor_pose] = u' ';
            increment_cursor_dodge_border(shell, 1);
            term->buffer[term->cursor_pose] = u' ';
            increment_cursor_dodge_border(shell, 1);
            break;
        case u'\b':
            if (term->cursor_pose > 0) {
                increment_cursor_dodge_border(shell, -1);
                term->buffer[term->cursor_pose] = u' ';
            }
            break;
        default:
            term->buffer[term->cursor_pose] = c;
            increment_cursor_dodge_border(shell, 1);
            break;
    }
    if (term->cursor_pose >= term->buffer_size) {
        term->cursor_pose = term->buffer_size - 1;
    }
}

kelp_error_t fishy_shell_putchar(fishy_shell_t* shell, char16_t c) {
    put_char(shell, c);

    return KELP_OK;
}

kelp_error_t fishy_shell_init(fishy_shell_t* shell, fishy_term_t* term) {
    FAIL_IF_NULL(shell);
    FAIL_IF_NULL(term);

    shell->term = term;
    shell->stage = FISHY_SHELL_STARTUP;
    fishy_term_init(term);

    return KELP_OK;
}

kelp_error_t fishy_shell_update(fishy_shell_t* shell) {

    fishy_term_t *term = shell->term;

    switch (shell->stage) {
        case FISHY_SHELL_STARTUP:
            shell->stage = FISHY_SHELL_CLEAR;
            shell->ticks = 0;
            break;
        case FISHY_SHELL_CLEAR:
            fishy_shell_clear(shell);
            clear_and_reset_input(shell);

            // move cursor to where input will appear
            fishy_term_move_putchar(term, u'$', 1, term->height - 4);
            fishy_term_putchar(term, u' ');
            shell->prompt_cursor = term->cursor_pose; // save cursor position
            term->buffer[term->cursor_pose] = u'_'; // display cursor

            shell->stage = FISHY_SHELL_PROMPT;
            break;

        case FISHY_SHELL_PROMPT:
            shell->ticks++;
            bool needs_update = false;

            // move cursor back to where input will appear
            term->cursor_pose = shell->prompt_cursor;
            term->buffer[term->cursor_pose] = u' '; // remove cursor

            uint8_t input = '\0';
            while (term->getchar(&input) == KELP_OK) {

                if (input == '\b') {
                    if (shell->input_size > 0) {
                        shell->input[--shell->input_size] = '\0';
                        put_char(shell, input);
                    } else {
                        if (term->interface_type == FISHY_INTERFACE_SERIAL) term->serial_putchar(7); // bell
                    }
                    needs_update = true;
                    continue;
                }

                // only except basic symbols
                if (input >= 32 && input <= 126) {
                    // if there is room
                    if (shell->input_size < sizeof(shell->input)) {
                        shell->input[shell->input_size++] = input;
                        put_char(shell, input);
                        needs_update = true;
                    }
                }
            }

            shell->prompt_cursor = term->cursor_pose;
            term->buffer[term->cursor_pose] = u'_';

            if (shell->ticks >= 25) {
                print_footer(shell);
                shell->ticks = 0;
                needs_update = true;
            }

            if (needs_update) {
                fishy_term_flush(term);
            }
            break;

        case FISHY_SHELL_EXECUTE:
            break;

        case FISHY_SHELL_SUPPORT:
            break;

        case FISHY_SHEL_CLEANUP:
            break;
    }

    return KELP_OK;
}

kelp_error_t fishy_shell_clear(fishy_shell_t* shell) {
    FAIL_IF_NULL(shell);
    FAIL_IF_NULL(shell->term);

    fishy_term_t* term = shell->term;

    // TODO move to terminal struct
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
        if (i == term->height - 3 || i == term->height - 5) {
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
