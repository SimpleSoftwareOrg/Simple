#ifndef LIB_VIEW_MARKS_MARKS_H
#define LIB_VIEW_MARKS_MARKS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    MARKS_MAX = 32,
    MARKS_PARTS_MAX = 8,
    MARKS_BOXES_MAX = 512,
    MARKS_VARIANTS_MAX = 3,
    MARKS_NAME_MAX = 64,
    MARKS_LABEL_MAX = 80,
    MARKS_TEXT_MAX = 2000,
    MARKS_PIXELS_MAX = 65536,
    MARKS_WHOLE = 1000,
    MARKS_LINE_MAX = 12760
};

typedef enum {
    MARKS_TAKEN = 0,
    MARKS_BAD_PAGE,
    MARKS_BAD_WIDTH,
    MARKS_BAD_PLACE,
    MARKS_BAD_PART,
    MARKS_BAD_TEXT,
    MARKS_OTHER_PAGE,
    MARKS_FULL
} marks_rc;

typedef enum { MARKS_PLACE_ONLY = 0, MARKS_STILL_THERE, MARKS_GONE } marks_state;

typedef struct marks_part {
    core_str_t name;
    core_str_t kind;
    core_str_t label;
} marks_part;

typedef struct marks_parts {
    marks_part rows[MARKS_PARTS_MAX];
    uint32_t count;
    bool beside;
    uint8_t reserved[3];
} marks_parts;

typedef struct marks_box {
    marks_part part;
    int32_t left;
    int32_t top;
    uint32_t width;
    uint32_t height;
} marks_box;

typedef struct marks_picture {
    const marks_box *boxes;
    uint32_t count;
    uint32_t width;
    uint32_t height;
    uint8_t reserved[4];
} marks_picture;

typedef struct marks_place {
    uint32_t across;
    uint32_t down;
} marks_place;

typedef struct marks_press {
    core_str_t screen;
    core_str_t text;
    const marks_parts *parts;
    marks_place place;
    uint32_t variant;
    uint32_t width;
} marks_press;

typedef struct marks_mark {
    core_str_t screen;
    core_str_t text;
    marks_parts parts;
    marks_place place;
    uint32_t number;
    uint32_t variant;
    uint32_t width;
    uint8_t reserved[4];
} marks_mark;

typedef struct marks_list {
    marks_mark marks[MARKS_MAX];
    uint32_t count;
    uint8_t reserved[4];
} marks_list;

typedef struct marks_names {
    const core_str_t *names;
    uint32_t count;
    uint8_t reserved[4];
} marks_names;

typedef struct marks_fate {
    marks_state state;
    uint32_t around;
} marks_fate;

_Static_assert(sizeof(marks_mark) == 448, "a mark is 448 bytes");

__attribute__((warn_unused_result)) marks_rc marks_take(marks_list *list, const marks_press *press);
__attribute__((warn_unused_result)) bool marks_find(const marks_picture *picture, const marks_place *place, marks_parts *parts);
__attribute__((warn_unused_result)) bool marks_text(const marks_mark *mark, core_buf_t *text);
__attribute__((warn_unused_result)) uint32_t marks_next(const marks_list *list, const marks_names *page, marks_fate *fates);

#endif
