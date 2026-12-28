//
// Created by wolfboy on 11/21/26.
//

#include "fishy_shell.h"

#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "error_codes.h"
#include "scheduler_internal.h"
#include "hardware/gpio.h"

extern char16_t utf8_to_char16(const char** utf8);
extern kelp_error_t serial_putchar(fishy_interface_t* interface, char c);
extern kelp_error_t serial_getchar(fishy_interface_t* interface, char* c);

static void print_progress_bar(fishy_shell_t* shell, uint32_t size, uint16_t current, uint16_t total) {
    fishy_term_t* term = shell->term;

    uint32_t bar_length = size - 6;
    float ratio = (float) current / total;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    char16_t* block_chars = &shell->char_map[9];

    uint32_t total_eighths = lround(bar_length * ratio * 8);
    uint32_t full_blocks = total_eighths / 8;
    uint32_t partial_block = total_eighths % 8;

    // Look like this: 13%[====              ] or make it more granular with █ 	▉ 	▊ 	▋ 	▌ 	▍ 	▎ 	▏ block characters

    uint32_t percentage = lround(ratio * 100);
    fishy_term_putchar(term, (uint8_t) (percentage / 100) + 48);
    fishy_term_putchar(term, (uint8_t) ((percentage / 10) % 10) + 48);
    fishy_term_putchar(term, (uint8_t) ((percentage % 10)) + 48);

    fishy_term_putchar(term, u'%');

    fishy_term_putchar(term, block_chars[8]);

    for (uint32_t i = 0; i < bar_length; i++) {
        if (i < full_blocks) {
            fishy_term_putchar(term, block_chars[0]);
        } else if (i == full_blocks && partial_block > 0) {
            fishy_term_putchar(term, block_chars[partial_block]);
        } else {
            fishy_term_putchar(term, u' ');
        }
    }

    fishy_term_putchar(term, block_chars[9]);
}

static void print_footer(fishy_shell_t* shell) {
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
#if (CORE_COUNT > 1)
    print_progress_bar(shell, 8, get_core_usage(0), 100);
    fishy_term_putchar(term, u' ');
    print_progress_bar(shell, 8, get_core_usage(1), 100);
#else
    print_progress_bar(shell, 17, get_core_usage(0), 100);
#endif

    frame = (frame + 1) % 4;
}

static void clear_and_reset_input(fishy_shell_t* shell) {
    memset(shell->prompt, '\0', sizeof(shell->prompt));
    shell->prompt_size = 0;
    shell->prompt_cursor = 0;
    shell->prompt_scroll = 0;
    shell->esc_state = 0;
    shell->needs_update = true;
}

static void clear_and_reset_output(fishy_shell_t* shell) {
    shell->output_row = 0;
    shell->output_column = 0;
}

#define START_OF_ROW(r) (((r) + 1) * shell->term->width + 1)

static void output_scroll(fishy_shell_t* shell) {
    FISHY_DEBUG("Scrolling output");
    uint32_t size = (shell->term->width - 2);
    uint32_t row = shell->term->height - 6;

    for (uint32_t i = 0; i + 1 < row; i++) {
        char16_t* src = &shell->term->buffer[START_OF_ROW(i + 1)];
        char16_t* dest = &shell->term->buffer[START_OF_ROW(i)];
        memmove(dest, src, size * sizeof(char16_t));
    }

    char16_t* from = &shell->term->buffer[START_OF_ROW(row - 1)];
    for (uint32_t i = 0; i < size; i++) {
        from[i] = u' ';
    }

    shell->output_row--;
}

static void output_put_char(fishy_shell_t* shell, char16_t c) {
    uint32_t bottom_row = shell->term->height - 6;
    uint32_t row_width = (shell->term->width - 2);

    switch (c) {
        case u'\0':
            break;
        case u'\n':
            if (shell->output_row >= bottom_row) {
                output_scroll(shell);
            }
            shell->output_row++;
            shell->output_column = 0;
            break;
        case u'\r':
            shell->output_column = 0;
            break;
        default:
            if (c >= 32) {
                if (shell->output_column >= row_width) {
                    shell->output_row++;
                    shell->output_column = 0;
                }
                if (shell->output_row >= bottom_row) {
                    output_scroll(shell);
                }
                char16_t* current_row = &shell->term->buffer[START_OF_ROW(shell->output_row)];
                current_row[shell->output_column] = c;
                shell->output_column++;
            }
            break;
    }
}

static void prompt_insert(fishy_shell_t* shell, char c) {
    if (shell->prompt_size >= sizeof(shell->prompt) - 1) {
        if (shell->term->interface->type == FISHY_INTERFACE_SERIAL) {
            serial_putchar(shell->term->interface, 7); // bell
        }
        return;
    }

    if (shell->prompt_cursor == shell->prompt_size) {
        shell->prompt[shell->prompt_cursor] = c;
    } else {
        char* at = &shell->prompt[shell->prompt_cursor];
        memmove(at + 1, at, shell->prompt_size - shell->prompt_cursor + 1);
        *at = c;
    }
    shell->prompt_cursor++;
    shell->prompt_size++;
}

static void prompt_remove(fishy_shell_t* shell) {
    if (shell->prompt_cursor == 0) {
        if (shell->term->interface->type == FISHY_INTERFACE_SERIAL) {
            serial_putchar(shell->term->interface, 7); // bell
        }
        return;
    }

    if (shell->prompt_cursor == shell->prompt_size) {
        shell->prompt[shell->prompt_cursor - 1] = u'\0';
    } else {
        char* at = &shell->prompt[shell->prompt_cursor - 1];
        memmove(at, at + 1, shell->prompt_size - shell->prompt_cursor + 1);
    }
    shell->prompt_cursor--;
    shell->prompt_size--;
}

static void handle_input(fishy_shell_t* shell, uint8_t c) {
    if (shell->esc_state == 1) {
        shell->esc_state = (c == '[') ? 2 : 0;
        return;
    }
    if (shell->esc_state == 2) {
        if (c >= 0x20 && c <= 0x3F) return; // parameter bytes
        shell->esc_state = 0;
        if (c == 'A') shell->prompt_cursor = 0;
        if (c == 'B') shell->prompt_cursor = shell->prompt_size;
        if (c == 'D' && shell->prompt_cursor > 0) shell->prompt_cursor--;
        if (c == 'C' && shell->prompt_cursor < shell->prompt_size) shell->prompt_cursor++;
        return;
    }

    if (c == 0x1B) {
        shell->esc_state = 1;
    } else if (c == '\b' || c == 0x7F) {
        prompt_remove(shell);
    } else if (c == '\r') {
        FISHY_DEBUG("Prompt: %s", shell->prompt);
        fishy_shell_print(shell, "$ ");
        fishy_shell_print(shell, shell->prompt);
        fishy_shell_print(shell, "\n");
        shell->stage = FISHY_SHELL_EXECUTE;
    } else if (c >= 32 && c <= 126) {
        prompt_insert(shell, c);
    } else {
        FISHY_DEBUG("Unhandled character: %X\n", c);
    }
}

static void follow_cursor(fishy_shell_t* shell, uint32_t width) {
    const int32_t margin = 4;
    int32_t cursor = shell->prompt_cursor;
    int32_t scroll = shell->prompt_scroll;
    int32_t max = (int32_t) shell->prompt_size + 1 - (int32_t) width; // +1: cell after the text

    if (cursor < scroll + margin) {
        scroll = cursor - margin;
    }
    if (cursor >= scroll + (int32_t) width - margin) {
        scroll = cursor + margin + 1 - (int32_t) width;
    }

    if (scroll > max) {
        scroll = max;
    }
    if (scroll < 0) {
        scroll = 0;
    }

    shell->prompt_scroll = scroll;
}

static void draw_prompt(fishy_shell_t* shell) {
    fishy_term_t* term = shell->term;
    uint32_t view = term->width - 4;
    char16_t* prompt_box = &term->buffer[(term->height - 4) * term->width + 3];

    follow_cursor(shell, view);

    for (uint32_t x = 0; x < view; x++) {
        uint32_t i = shell->prompt_scroll + x;

        if (i < shell->prompt_size) {
            prompt_box[x] = (char16_t) shell->prompt[i];
        } else {
            prompt_box[x] = u' ';
        }

        if (i == shell->prompt_cursor) {
            if (i == shell->prompt_size) {
                prompt_box[x] = u'_';
            } else if (shell->force_ASCII) {
                prompt_box[x] = u'#';
            } else {
                prompt_box[x] = u'█';
            }
        }
    }
}

static char* split_args(char* str, char** save) {
    bool inside_quotes = false;

    if (str == NULL) {
        str = *save;
        if (str == NULL) {
            return NULL;
        }
    }

    while (*str == ' ') {
        str++;
    }

    if (*str == '\0') {
        *save = NULL;
        return NULL;
    }

    char* token = str;

    while (*str != '\0') {

        if (*str == ' ' && !inside_quotes) {
            *str++ = '\0';
            *save = str;
            break;
        }

        if (*str == '"') {
            *str = '\0';
            str++;
            if (!inside_quotes) {
                inside_quotes = true;
                token = str;
                continue;
            } else {
                inside_quotes = false;
                break;
            }
        }

        str++;
    }

    *save = str;

    return token;
}

kelp_error_t fishy_shell_putchar(fishy_shell_t* shell, char16_t c) {
    output_put_char(shell, c);
    shell->needs_update = true;
    return KELP_OK;
}

kelp_error_t fishy_shell_print(fishy_shell_t* shell, char* str) {
    uint32_t length = strlen(str);
    if (length > 0) {
        const char* s = str;
        for (uint32_t i = 0; i < length; i++) {
            char16_t c = utf8_to_char16(&s);
            output_put_char(shell, c);
        }
    }

    shell->needs_update = true;
    return KELP_OK;
}

kelp_error_t fishy_shell_printf(fishy_shell_t* shell, char* format, ...) {
    va_list args;

    char* str = shell->term->printf_buffer;

    va_start(args, format);
    int32_t length = vsnprintf(str, shell->term->printf_buffer_size, format, args);
    va_end(args);

    if (length > 0) {
        const char* s = str;
        for (uint32_t i = 0; i < length; i++) {
            char16_t c = utf8_to_char16(&s);
            output_put_char(shell, c);
        }
    }

    shell->needs_update = true;
    return KELP_OK;
}

kelp_error_t fishy_shell_init(fishy_shell_t* shell, fishy_term_t* term) {
    FAIL_IF_NULL(shell);
    FAIL_IF_NULL(term);

    FISHY_DEBUG("Initializing fiSHy shell!");

    if (shell->force_ASCII) {
        shell->char_map[0] = u'+';
        shell->char_map[1] = u'+';
        shell->char_map[2] = u'|';
        shell->char_map[3] = u'-';
        shell->char_map[4] = u'+';
        shell->char_map[5] = u'+';
        shell->char_map[6] = u'+';
        shell->char_map[7] = u'+';
        shell->char_map[8] = u'-';
        shell->char_map[9] = u'=';
        shell->char_map[10] = u'-';
        shell->char_map[11] = u'-';
        shell->char_map[12] = u'-';
        shell->char_map[13] = u'-';
        shell->char_map[14] = u'=';
        shell->char_map[15] = u'=';
        shell->char_map[16] = u'=';
        shell->char_map[17] = u'[';
        shell->char_map[18] = u']';
    } else {
        shell->char_map[0] = u'╔';
        shell->char_map[1] = u'╗';
        shell->char_map[2] = u'║';
        shell->char_map[3] = u'═';
        shell->char_map[4] = u'╚';
        shell->char_map[5] = u'╝';
        shell->char_map[6] = u'╟';
        shell->char_map[7] = u'╢';
        shell->char_map[8] = u'─';
        shell->char_map[9] = u'█';
        shell->char_map[10] = u'▏';
        shell->char_map[11] = u'▎';
        shell->char_map[12] = u'▍';
        shell->char_map[13] = u'▌';
        shell->char_map[14] = u'▋';
        shell->char_map[15] = u'▊';
        shell->char_map[16] = u'▉';
        shell->char_map[17] = u'┃';
        shell->char_map[18] = u'┃';
    }

    shell->needs_update = false;
    shell->running = true;
    shell->command_callback_list = NULL;

    shell->term = term;
    shell->stage = FISHY_SHELL_STARTUP;

    return KELP_OK;
}

kelp_error_t fishy_register_command(fishy_shell_t* shell, fishy_command_t* command) {
    command->next = shell->command_callback_list;
    shell->command_callback_list = command;
    return KELP_OK;
}

kelp_error_t fishy_shell_update(fishy_shell_t* shell) {
    fishy_term_t* term = shell->term;

    switch (shell->stage) {
        case FISHY_SHELL_STARTUP:
            FISHY_DEBUG("Starting fiSHy shell!");
            shell->stage = FISHY_SHELL_CLEAR;
            shell->ticks = 0;
            break;
        case FISHY_SHELL_CLEAR:
            fishy_shell_clear(shell);

            // move cursor to where input will appear
            fishy_term_move_putchar(term, u'$', 1, term->height - 4);
            draw_prompt(shell);
            fishy_term_flush(term);

            shell->stage = FISHY_SHELL_PROMPT;
            break;

        case FISHY_SHELL_PROMPT:
            shell->ticks++;

            uint8_t input = '\0';
            while (shell->stage == FISHY_SHELL_PROMPT && serial_getchar(shell->term->interface, &input) == KELP_OK) {
                handle_input(shell, input);
                shell->needs_update = true;
            }

            if (shell->needs_update) {
                draw_prompt(shell);
                shell->needs_update = true;
            }

            if (shell->ticks >= 25) {
                print_footer(shell);
                shell->ticks = 0;
                shell->needs_update = true;
            }

            if (shell->needs_update) {
                fishy_term_flush(term);
                shell->needs_update = false;
            }
            break;

        case FISHY_SHELL_EXECUTE:
            const char* delimiters = " \t\n";
            char* s = shell->prompt;
            char* save;
            bool inside_quotes = false;

            char* command_name = split_args(s, &save);

            char* arguments[16];
            int count = 0;

            char* argument = split_args(NULL, &save);
            while (argument != NULL && count < 16) {
                arguments[count++] = argument;
                argument = split_args(NULL, &save);
            }

            fishy_command_t* command = shell->command_callback_list;
            while (command != NULL) {
                if (strcmp(command->name, command_name) == 0) {
                    shell->stage = FISHY_SHELL_PROMPT;
                    command->callback(shell, count, arguments);
                    clear_and_reset_input(shell);
                    return KELP_OK;
                }
                command = command->next;
            }

            fishy_shell_printf(shell, "Command not found: %s\n", command_name);
            clear_and_reset_input(shell);
            shell->stage = FISHY_SHELL_PROMPT;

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

    FISHY_DEBUG("Clearing shell");

    fishy_term_t* term = shell->term;
    char16_t* char_map = shell->char_map;

    clear_and_reset_input(shell);
    clear_and_reset_output(shell);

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

// TODO denit functions