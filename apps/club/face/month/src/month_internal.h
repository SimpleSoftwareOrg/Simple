#ifndef APPS_CLUB_FACE_MONTH_SRC_MONTH_INTERNAL_H
#define APPS_CLUB_FACE_MONTH_SRC_MONTH_INTERNAL_H

#include "apps/club/face/month/month.h"

enum {
    MONTH_SHAPE_MONTH = 1,
    MONTH_SHAPE_ENTRY = 2,
    MONTH_SHAPE_TROUBLE = 3
};

enum {
    MONTH_KEY_ROW = 1,
    MONTH_KEY_HEADLINE = 2,
    MONTH_KEY_TODAY = 3,
    MONTH_KEY_CHOSEN = 4,
    MONTH_KEY_EMPTY_WORDS = 5,
    MONTH_KEY_DAY = 6,
    MONTH_KEY_TEXT = 7,
    MONTH_KEY_TIME = 8,
    MONTH_KEY_STATE = 9,
    MONTH_KEY_TO = 10
};

enum {
    MONTH_COMING_MAX = 40,
    MONTH_PAST_MAX = 20,
    MONTH_HEADLINE_BYTES = 64
};

typedef struct month_slot_info {
    uint16_t start;
    uint16_t end;
    int32_t day;
} month_slot_info;

typedef struct month_coming_head {
    uint32_t nights;
    int32_t chosen_day;
    bool has_chosen;
    bool cut;
    uint8_t reserved[2];
} month_coming_head;

bool month_read_ready(uint8_t state, const rows_data *data);
bool month_row_valid(const rows_data *data, rows_place place, int32_t *out_day);
rows_place month_place_of(month_slot_info info);
bool month_event_in(const rows_data *data, const month_slot_info *items, uint32_t count, core_str_t event_id);
void month_insert_sorted(month_slot_info *items, uint32_t count, month_slot_info added);
void month_scan_coming_head(const month_ask *ask, int32_t today, month_coming_head *head);
int32_t month_emit_past(rows *builder, const month_ask *ask, bool *extra_cut);
void month_emit_coming(rows *builder, const month_ask *ask, int32_t min_day);

#endif
