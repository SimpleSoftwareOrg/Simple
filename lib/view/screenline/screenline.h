#ifndef LIB_VIEW_SCREENLINE_SCREENLINE_H
#define LIB_VIEW_SCREENLINE_SCREENLINE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/screenline/screenreason.h"

enum { SCREENLINE_NAME_MAX = 24, SCREENLINE_VALUE_MAX = 48, SCREENLINE_TITLE_BYTES = 88, SCREENLINE_TITLE_LETTERS = 40 };

typedef struct screenline_limits {
    uint16_t line_max;
    uint16_t lines_max;
    uint16_t text_max;
    uint16_t reserved;
} screenline_limits;

typedef enum screenline_word {
    SCREENLINE_MOVE = 1,
    SCREENLINE_ADD,
    SCREENLINE_CLOSE,
    SCREENLINE_SET,
    SCREENLINE_SIZE,
    SCREENLINE_TITLE,
    SCREENLINE_NEW,
    SCREENLINE_DROP,
    SCREENLINE_UNDO,
    SCREENLINE_STANDARD,
    SCREENLINE_ADOPT,
    SCREENLINE_FROM,
    SCREENLINE_WITH,
    SCREENLINE_COLUMNS,
    SCREENLINE_ROWS,
    SCREENLINE_SORT,
    SCREENLINE_ONLY
} screenline_word;

typedef enum screenline_side { SCREENLINE_NOWHERE = 0, SCREENLINE_TOP, SCREENLINE_BOTTOM } screenline_side;

typedef struct screenline {
    uint8_t word;
    uint8_t side;
    uint8_t reserved[2];
    uint32_t number;
    core_str_t name;
    core_str_t target;
    core_str_t key;
    core_str_t value;
    core_str_t words;
} screenline;

typedef struct screenline_fault {
    uint16_t reason;
    uint8_t line;
    uint8_t reserved;
} screenline_fault;

__attribute__((warn_unused_result)) uint16_t screenline_read(const screenline_limits *limits, core_str_t text, screenline *line);
__attribute__((warn_unused_result)) bool screenline_write(const screenline_limits *limits, const screenline *line, core_buf_t *text);
__attribute__((warn_unused_result)) bool screenline_next(core_str_t *rest, core_str_t *line);
__attribute__((warn_unused_result)) bool screenline_is_name(core_str_t text);
__attribute__((warn_unused_result)) bool screenline_is_value(core_str_t text);
__attribute__((warn_unused_result)) uint16_t screenline_title(core_str_t words);
__attribute__((warn_unused_result)) uint8_t screenline_copy_of(core_str_t name, core_str_t *block);

#endif
