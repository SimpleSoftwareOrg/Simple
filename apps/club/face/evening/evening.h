#ifndef APPS_CLUB_FACE_EVENING_EVENING_H
#define APPS_CLUB_FACE_EVENING_EVENING_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"

enum {
    EVENING_SHAPE_NIGHT = 1,
    EVENING_SHAPE_CALM = 2,
    EVENING_SHAPE_TROUBLE = 3,
    EVENING_SHAPE_BEFORE = 4,
    EVENING_SHAPE_EVENT = 5,
    EVENING_SHAPE_STATE = 8,
    EVENING_SHAPE_WAY = 11,
    EVENING_SHAPE_BEFORE_MINE = 12,
    EVENING_SHAPE_BEFORE_HEAD = 14,
    EVENING_SHAPE_BEFORE_LINE_UP = 15,
    EVENING_SHAPE_EVENT_FIRST = 24,
    EVENING_SHAPE_EVENT_MORE = 25,
    EVENING_SHAPE_WORK = 26,
    EVENING_SHAPE_WORDS = 27,
    EVENING_SHAPE_DOOR = 28,
    EVENING_SHAPE_WORK_LINE = 30,
    EVENING_SHAPE_TICKET = 32,
    EVENING_SHAPE_DRESS = 33
};

enum {
    EVENING_KEY_ROW = 1,
    EVENING_KEY_NIGHT = 2,
    EVENING_KEY_DAY_WORDS = 3,
    EVENING_KEY_COUNT = 4,
    EVENING_KEY_EARLIER = 5,
    EVENING_KEY_LATER = 6,
    EVENING_KEY_EARLIER_WORDS = 7,
    EVENING_KEY_LATER_WORDS = 8,
    EVENING_KEY_TEXT = 9,
    EVENING_KEY_TITLE = 10,
    EVENING_KEY_TIME_WORDS = 11,
    EVENING_KEY_LINK = 15,
    EVENING_KEY_NAME = 22,
    EVENING_KEY_PRICE = 23,
    EVENING_KEY_HEADING = 24
};

enum {
    EVENING_PLAN_COLUMNS = 34,
    EVENING_PLAN_LISTS = 17,
    EVENING_EVENT_ROWS_MAX = 40,
    EVENING_SHIFT_ROWS_MAX = 40,
    EVENING_OTHER_ROWS_MAX = 40,
    EVENING_JOINED_BYTES = 256
};

typedef struct evening_events_ask {
    const rows_data *cal_data;
    const rows_data *shift_data;
    rows_place cal_root;
    uint64_t event_first_bits;
    uint64_t shift_here_bits;
    uint64_t cal_rest;
    int32_t shown_night;
    int32_t today;
    bool has_night;
    bool has_today;
    bool has_shifts;
    uint8_t reserved[5];
} evening_events_ask;

extern const rows_field evening_plan_columns[EVENING_PLAN_COLUMNS];
extern const rows_list evening_plan_lists[EVENING_PLAN_LISTS];
extern const rows_table evening_plan_table;

void evening_emit_events(rows *builder, const evening_events_ask *ask);

#endif
