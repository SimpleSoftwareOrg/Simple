#ifndef LIB_VIEW_ROWSPANEL_ROWSPANEL_H
#define LIB_VIEW_ROWSPANEL_ROWSPANEL_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/panels/panels.h"

enum {
    ROWSPANEL_ROWS_MAX = 48,
    ROWSPANEL_PARTS_MAX = 54,
    ROWSPANEL_COLUMNS_MAX = 5,
    ROWSPANEL_TITLE_MAX = 96,
    ROWSPANEL_NOTE_MAX = 120,
    ROWSPANEL_LABEL_MAX = 24,
    ROWSPANEL_NAME_MAX = 64,
    ROWSPANEL_SENTENCE_MAX = 160,
    ROWSPANEL_SHARE_FULL = 1000,
    ROWSPANEL_JSON_MAX = 24576
};

typedef enum {
    ROWSPANEL_CALM = 0,
    ROWSPANEL_ASKS,
    ROWSPANEL_REVIEW,
    ROWSPANEL_BROKEN,
    ROWSPANEL_STUCK,
    ROWSPANEL_RUNS,
    ROWSPANEL_WAITS,
    ROWSPANEL_DONE,
    ROWSPANEL_UNKNOWN,
    ROWSPANEL_STATES
} rowspanel_state;

typedef enum { ROWSPANEL_LINE = 0, ROWSPANEL_LIST, ROWSPANEL_TABLE } rowspanel_form;

typedef enum { ROWSPANEL_ITEM = 0, ROWSPANEL_MACHINE, ROWSPANEL_ACCOUNT, ROWSPANEL_FOLDER } rowspanel_thing;

typedef enum { ROWSPANEL_TITLE = 0, ROWSPANEL_NOTE, ROWSPANEL_LABEL, ROWSPANEL_TIME, ROWSPANEL_COUNT } rowspanel_field;

typedef enum { ROWSPANEL_HAS_COUNT = 1, ROWSPANEL_HAS_SHARE = 2, ROWSPANEL_HAS_DUE = 4 } rowspanel_has;

typedef struct rowspanel_row {
    core_str_t key;
    core_str_t title;
    core_str_t note;
    core_str_t label;
    core_str_t time;
    uint32_t count;
    uint16_t share;
    uint16_t due;
    rowspanel_state state;
    uint8_t has;
    uint8_t reserved[3];
} rowspanel_row;

typedef struct rowspanel_column {
    core_str_t title;
    rowspanel_field field;
    uint8_t reserved[4];
} rowspanel_column;

typedef struct rowspanel_news {
    uint64_t heard;
    uint64_t now;
    uint64_t good_for;
} rowspanel_news;

typedef struct rowspanel_list {
    core_str_t title;
    core_str_t says;
    core_str_t empty;
    core_str_t unknown;
    core_str_t more;
    core_str_t open;
    core_str_t all;
    core_str_t words[ROWSPANEL_STATES];
    const rowspanel_row *rows;
    const rowspanel_column *columns;
    rowspanel_news news;
    uint32_t row_count;
    uint32_t total;
    uint32_t column_count;
    rowspanel_form form;
    rowspanel_thing thing;
    uint8_t reserved[4];
} rowspanel_list;

typedef struct rowspanel_room {
    uint32_t picked[ROWSPANEL_ROWS_MAX];
    char json[ROWSPANEL_JSON_MAX];
} rowspanel_room;

__attribute__((warn_unused_result)) uint32_t rowspanel_draw(panels_pen *pen, const rowspanel_list *list, rowspanel_room *room);

#endif
