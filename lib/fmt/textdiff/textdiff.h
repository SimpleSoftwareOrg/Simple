#ifndef LIB_FMT_TEXTDIFF_TEXTDIFF_H
#define LIB_FMT_TEXTDIFF_TEXTDIFF_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    TEXTDIFF_LINES_MOST = 65536,
    TEXTDIFF_BYTES_MOST = 16777216,
    TEXTDIFF_EDITS_MOST = 1024,
    TEXTDIFF_AROUND = 3,
    TEXTDIFF_BOTH_SIDES = 131072,
    TEXTDIFF_WALK_ROOM = 525825,
    TEXTDIFF_PIECES = 5,
    TEXTDIFF_HEAD_ROOM = 160
};

typedef enum textdiff_answer {
    TEXTDIFF_SAME = 0,
    TEXTDIFF_CHANGED,
    TEXTDIFF_BINARY,
    TEXTDIFF_BAD_NAME,
    TEXTDIFF_TOO_LONG,
    TEXTDIFF_TOO_MANY_LINES
} textdiff_answer;

typedef struct textdiff_ask {
    core_str_t old_name;
    core_str_t new_name;
    core_str_t old_text;
    core_str_t new_text;
    uint32_t around;
} textdiff_ask;

typedef struct textdiff_counts {
    uint32_t added;
    uint32_t removed;
} textdiff_counts;

typedef struct textdiff_spot {
    uint32_t old_line;
    uint32_t new_line;
} textdiff_spot;

typedef struct textdiff_side {
    core_str_t text;
    uint32_t count;
    uint32_t kept_count;
    uint32_t starts[TEXTDIFF_LINES_MOST + 1];
    uint32_t kinds[TEXTDIFF_LINES_MOST];
    uint32_t kept[TEXTDIFF_LINES_MOST];
    bool changed[TEXTDIFF_LINES_MOST];
} textdiff_side;

typedef struct textdiff_print {
    textdiff_spot here;
    textdiff_spot end;
    uint32_t around;
    uint32_t looked;
    uint32_t heading;
    uint32_t piece_at;
    uint32_t piece_count;
    uint32_t zero;
    core_str_t pieces[TEXTDIFF_PIECES];
} textdiff_print;

typedef struct textdiff {
    textdiff_side old_side;
    textdiff_side new_side;
    uint32_t order[TEXTDIFF_BOTH_SIDES];
    uint32_t spare[TEXTDIFF_BOTH_SIDES];
    uint32_t walk[TEXTDIFF_WALK_ROOM];
    textdiff_counts counts;
    textdiff_print print;
    char head[TEXTDIFF_HEAD_ROOM];
} textdiff;

_Static_assert(sizeof(textdiff) == 4856168, "a difference is 4,856,168 bytes");

__attribute__((warn_unused_result)) textdiff_answer textdiff_begin(textdiff *diff, const textdiff_ask *ask);
__attribute__((warn_unused_result)) bool textdiff_next(textdiff *diff, core_str_t *piece);
__attribute__((warn_unused_result)) textdiff_counts textdiff_stat(const textdiff *diff);

#endif
