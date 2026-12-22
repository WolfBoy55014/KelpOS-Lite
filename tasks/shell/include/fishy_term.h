//
// Created by wolfboy on 11/17/26.
//

#ifndef FISHY_TERM_H
#define FISHY_TERM_H

#include <stdbool.h>

#include "error_codes.h"
#include <stdint.h>

#ifndef NDEBUG
  #define FISHY_DEBUG(fmt, ...) \
      printf("[FISHY] %s:%d (%s): " fmt "\n", \
              __FILE__, __LINE__, __func__, ##__VA_ARGS__)
#else
  #define FISHY_DEBUG(fmt, ...) ((void)0)
#endif

#define FAIL_IF_NULL(x) if ((x) == NULL) { return KELP_PROTOCOL; };

#ifndef CHAR16
#define CHAR16
typedef uint16_t char16_t;
#endif

typedef enum {
    FISHY_INTERFACE_SERIAL,
    FISHY_INTERFACE_DISPLAY,
} fishy_interface_t;

typedef kelp_error_t (*fishy_term_serial_putchar_fn)(uint8_t c);
typedef kelp_error_t (*fishy_term_display_putchar_fn)(uint8_t c, uint32_t x, uint32_t y);
typedef kelp_error_t (*fishy_term_getchar_fn)(uint8_t* c);

typedef struct {
    uint32_t height;
    uint32_t width;
    char16_t* buffer;
    uint32_t buffer_size;
    uint32_t cursor_pose;
    uint32_t* hash_buffer;
    char* printf_buffer;
    uint32_t printf_buffer_size;
    bool flush_on_write;
    bool do_partial_updates;
    uint32_t current_line;
    fishy_interface_t interface_type;
    union {
        fishy_term_serial_putchar_fn serial_putchar;
        fishy_term_display_putchar_fn display_putchar;
    };
    fishy_term_getchar_fn getchar;
} fishy_term_t;

kelp_error_t fishy_term_init(fishy_term_t* term);
kelp_error_t fishy_term_deinit(fishy_term_t* term);

kelp_error_t fishy_term_resize(fishy_term_t* term, uint32_t width, uint32_t height);

kelp_error_t fishy_term_move(fishy_term_t* term, uint32_t x, uint32_t y);
kelp_error_t fishy_term_flush(fishy_term_t* term);

kelp_error_t fishy_term_putchar(fishy_term_t* term, char16_t c);
kelp_error_t fishy_term_move_putchar(fishy_term_t* term, char16_t c, uint32_t x, uint32_t y);
kelp_error_t fishy_term_getchar(fishy_term_t* term, char16_t* c, uint32_t x, uint32_t y);

kelp_error_t fishy_term_print(fishy_term_t* term, char16_t* str, uint32_t len);
kelp_error_t fishy_term_printf(fishy_term_t* term, char* format, ...);

#endif //FISHY_TERM_H
