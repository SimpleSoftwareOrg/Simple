#ifndef LIB_FMT_INCLUDES_SRC_INCLUDES_INTERNAL_H
#define LIB_FMT_INCLUDES_SRC_INCLUDES_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/includes/includes.h"

enum { INCLUDES_LETTERS = 24 };

typedef struct includes_cursor {
    const char *bytes;
    size_t cur;
    size_t stop;
    uint32_t line;
} includes_cursor;

size_t includes_line_end(const includes_cursor *cursor, size_t place);
uint8_t includes_look(includes_cursor *cursor);
uint8_t includes_take(includes_cursor *cursor);
bool includes_is_blank(uint8_t byte);
bool includes_in_word(uint8_t byte);
bool includes_opens(includes_cursor cursor, char first, char second);
bool includes_comment(includes_cursor *cursor);
void includes_blanks(includes_cursor *cursor);
core_str_t includes_word(includes_cursor *cursor, char letters[INCLUDES_LETTERS + 1]);

#endif
