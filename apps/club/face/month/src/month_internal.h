#ifndef APPS_CLUB_FACE_MONTH_SRC_MONTH_INTERNAL_H
#define APPS_CLUB_FACE_MONTH_SRC_MONTH_INTERNAL_H

#include "apps/club/face/month/month.h"

enum { MONTH_SHAPE_MONTH = 1, MONTH_SHAPE_ENTRY = 2, MONTH_SHAPE_LATER = 3 };

enum {
    MONTH_KEY_ROW = 1,
    MONTH_KEY_COMING_COUNT = 2,
    MONTH_KEY_COMING_CUT = 3,
    MONTH_KEY_DUE_COUNT = 4,
    MONTH_KEY_TODAY_DAY = 5,
    MONTH_KEY_CHOSEN_DAY = 6,
    MONTH_KEY_PAST = 7,
    MONTH_KEY_TITLE = 8,
    MONTH_KEY_TITLE_SHORT = 9,
    MONTH_KEY_NIGHT_DAY = 10,
    MONTH_KEY_START_AT = 11,
    MONTH_KEY_STATE = 12,
    MONTH_KEY_LINE_UP_DUE = 13,
    MONTH_KEY_TO_NIGHT = 14
};

enum {
    MONTH_COMING_MAX = 40,
    MONTH_PAST_MAX = 20
};

typedef struct month_slot_info {
    uint16_t start;
    uint16_t end;
    int32_t day;
} month_slot_info;

typedef struct month_row_info {
    core_str_t event_id;
    int32_t day;
    uint8_t reserved[4];
} month_row_info;

typedef struct month_list {
    const rows_data *data;
    month_slot_info *items;
    uint32_t count;
    uint32_t capacity;
} month_list;

typedef struct month_night {
    const rows_data *data;
    month_slot_info slot;
    bool due;
    uint8_t reserved[7];
} month_night;

typedef struct month_coming_head {
    uint64_t due_bits;
    uint32_t nights;
    uint32_t due_nights;
    int32_t chosen_day;
    bool has_chosen;
    bool cut;
    bool due_read;
    uint8_t reserved[1];
} month_coming_head;

__attribute__((warn_unused_result)) bool month_read_ready(uint8_t state, const rows_data *data);
__attribute__((warn_unused_result)) bool month_row_valid(const rows_data *data, rows_place place, month_row_info *out_info, char digits[ROWS_DIGITS_BYTES]);
__attribute__((warn_unused_result)) bool month_make_slot(rows_place place, int32_t day, month_slot_info *out_slot);
__attribute__((warn_unused_result)) rows_place month_place_of(month_slot_info info);
__attribute__((warn_unused_result)) bool month_event_in(const month_list *list, int32_t day, core_str_t event_id);
void month_insert_sorted(month_slot_info *items, uint32_t count, month_slot_info added);
void month_collect_coming(const month_ask *ask, month_list *coming, bool *cut);
void month_collect_past(const month_ask *ask, const month_list *coming, month_list *past, bool *extra_cut);
void month_emit_month(rows *builder, const month_ask *ask, const month_list *coming, month_coming_head *head);
void month_merge_entries(rows *builder, const month_list *past, const month_list *coming, uint64_t due_bits);
void month_mark_due(const month_ask *ask, const month_list *coming, month_coming_head *head);
__attribute__((warn_unused_result)) bool month_due_is_marked(uint64_t due_bits, uint32_t index);

#endif
