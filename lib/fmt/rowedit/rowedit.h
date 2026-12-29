#ifndef LIB_FMT_ROWEDIT_ROWEDIT_H
#define LIB_FMT_ROWEDIT_ROWEDIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef enum rowedit_kind { ROWEDIT_END = 1, ROWEDIT_LIST = 2, ROWEDIT_SWAP = 3, ROWEDIT_DROP = 4 } rowedit_kind;

typedef enum rowedit_code {
    ROWEDIT_CHANGED = 1,
    ROWEDIT_SAME = 2,
    ROWEDIT_BAD_ROW = 3,
    ROWEDIT_NOT_ONE_LIST = 4,
    ROWEDIT_OPEN_LIST = 5,
    ROWEDIT_NOT_ONCE = 6,
    ROWEDIT_AGAIN = 7,
    ROWEDIT_NO_ROOM = 8
} rowedit_code;

typedef struct rowedit_row {
    rowedit_kind kind;
    core_str_t key;
    core_str_t old_text;
    core_str_t new_text;
} rowedit_row;

typedef struct rowedit_answer {
    rowedit_code code;
    size_t count;
} rowedit_answer;

__attribute__((warn_unused_result)) rowedit_answer rowedit_apply(core_buf_t *into, core_str_t text, const rowedit_row *row);

#endif
