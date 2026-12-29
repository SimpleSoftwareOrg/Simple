#ifndef LIB_VIEW_DRAWNSIGNS_DRAWNSIGNS_H
#define LIB_VIEW_DRAWNSIGNS_DRAWNSIGNS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/screenframe/screenframe.h"

enum {
    DRAWNSIGNS_MARK_BYTES = 12,
    DRAWNSIGNS_SHOW_MAX = 5,
    DRAWNSIGNS_PREFIX_BYTES = 24,
    DRAWNSIGNS_ITEM_MAX_BYTES = 43,
    DRAWNSIGNS_SEP_BYTES = 2,
    DRAWNSIGNS_MORE_MAX_BYTES = 21,
    DRAWNSIGNS_SUFFIX_BYTES = 2,
    DRAWNSIGNS_SENTENCE_MAX =
        DRAWNSIGNS_PREFIX_BYTES +
        DRAWNSIGNS_SHOW_MAX * DRAWNSIGNS_ITEM_MAX_BYTES +
        (DRAWNSIGNS_SHOW_MAX - 1) * DRAWNSIGNS_SEP_BYTES +
        DRAWNSIGNS_MORE_MAX_BYTES +
        DRAWNSIGNS_SUFFIX_BYTES
};

_Static_assert(DRAWNSIGNS_SENTENCE_MAX == 270, "longest drawn sentence size");

typedef struct drawnsigns_range {
    uint32_t first;
    uint32_t last;
} drawnsigns_range;

typedef struct drawnsigns_bundle {
    const drawnsigns_range *ranges;
    uint32_t range_count;
    uint32_t places;
    char mark[DRAWNSIGNS_MARK_BYTES + 1];
    uint8_t reserved[3];
} drawnsigns_bundle;

typedef enum drawnsigns_kind {
    DRAWNSIGNS_FONT = 0,
    DRAWNSIGNS_BROWSER,
    DRAWNSIGNS_NOT_SHOWN
} drawnsigns_kind;

typedef struct drawnsigns_sign {
    size_t start;
    size_t bytes;
    uint32_t number;
    uint32_t first;
    uint8_t kind;
    bool valid;
    bool line_break;
    bool keycap;
    bool hidden;
    uint8_t reserved[3];
} drawnsigns_sign;

typedef struct drawnsigns_walk {
    core_str_t text;
    const screenframe_letters *letters;
    const drawnsigns_bundle *bundle;
    size_t place;
    uint32_t number;
    uint8_t reserved[4];
} drawnsigns_walk;

typedef struct drawnsigns_miss {
    uint32_t number;
    uint32_t point;
    bool keycap;
    bool hidden;
    bool no_room;
    uint8_t reserved;
} drawnsigns_miss;

typedef struct drawnsigns_report {
    drawnsigns_miss items[DRAWNSIGNS_SHOW_MAX];
    uint32_t shown;
    uint32_t total;
} drawnsigns_report;

__attribute__((warn_unused_result)) const drawnsigns_bundle *drawnsigns_of(core_str_t mark);
void drawnsigns_walk_begin(drawnsigns_walk *walk, core_str_t text, const screenframe_letters *letters, const drawnsigns_bundle *bundle);
__attribute__((warn_unused_result)) bool drawnsigns_walk_next(drawnsigns_walk *walk, drawnsigns_sign *sign);
void drawnsigns_report_add(drawnsigns_report *report, const drawnsigns_sign *sign, bool no_room);
__attribute__((warn_unused_result)) size_t drawnsigns_sentence_len(const drawnsigns_report *report);
__attribute__((warn_unused_result)) bool drawnsigns_sentence_write(const drawnsigns_report *report, core_buf_t *out);
__attribute__((warn_unused_result)) bool drawnsigns_compose_sign(const screenframe_letters *letters, core_str_t piece, core_buf_t *out);

#endif
