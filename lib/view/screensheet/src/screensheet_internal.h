#ifndef LIB_VIEW_SCREENSHEET_SRC_SCREENSHEET_INTERNAL_H
#define LIB_VIEW_SCREENSHEET_SRC_SCREENSHEET_INTERNAL_H

#include "lib/view/screensheet/screensheet.h"

typedef enum screensheet_line {
    SCREENSHEET_TITLE_LINE = 0,
    SCREENSHEET_ORDER_LINE,
    SCREENSHEET_CLOSED_LINE,
    SCREENSHEET_ADDED_LINE,
    SCREENSHEET_SET_LINE,
    SCREENSHEET_SIZE_LINE,
    SCREENSHEET_UNKNOWN_LINE
} screensheet_line;

core_str_t screensheet_line_word(screensheet_line line);
screensheet_line screensheet_line_kind(core_str_t line, core_str_t *rest);
core_str_t screensheet_width_word(uint8_t width);
core_str_t screensheet_text(const char *bytes, size_t room);
bool screensheet_normal(const screensheet *sheet);

#endif
