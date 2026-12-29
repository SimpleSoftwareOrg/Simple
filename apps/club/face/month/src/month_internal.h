#ifndef APPS_CLUB_FACE_MONTH_SRC_MONTH_INTERNAL_H
#define APPS_CLUB_FACE_MONTH_SRC_MONTH_INTERNAL_H

#include "apps/club/face/month/month.h"

enum {
    MONTH_SHAPE_MONTH = 1,
    MONTH_SHAPE_ENTRY = 2,
    MONTH_SHAPE_TROUBLE = 3,
    MONTH_SHAPE_AFTER = 4,
    MONTH_SHAPE_LATER = 5,
    MONTH_SHAPE_NEED = 6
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
    MONTH_KEY_TO = 10,
    MONTH_KEY_TONE = 11,
    MONTH_KEY_MISS = 12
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

typedef struct month_coming_head {
    uint64_t due_bits;
    uint32_t nights;
    uint32_t due_nights;
    int32_t chosen_day;
    bool has_chosen;
    bool cut;
    uint8_t reserved[2];
} month_coming_head;

typedef struct month_header_info {
    core_str_t headline;
    int32_t today;
    int32_t chosen;
    bool past_cut;
    uint8_t reserved[7];
} month_header_info;

__attribute__((warn_unused_result)) bool month_read_ready(uint8_t state, const rows_data *data);
__attribute__((warn_unused_result)) bool month_row_valid(const rows_data *data, rows_place place, month_row_info *out_info, char digits[ROWS_DIGITS_BYTES]);
__attribute__((warn_unused_result)) bool month_make_slot(rows_place place, int32_t day, month_slot_info *out_slot);
__attribute__((warn_unused_result)) rows_place month_place_of(month_slot_info info);
__attribute__((warn_unused_result)) bool month_event_in(const month_list *list, int32_t day, core_str_t event_id);
void month_insert_sorted(month_slot_info *items, uint32_t count, month_slot_info added);
void month_finish_header(rows *builder, const month_ask *ask, const month_coming_head *head, const month_header_info *base);
void month_emit_past_trouble(rows *builder);
void month_collect_coming(const month_ask *ask, month_list *coming, bool *cut);
void month_compute_head(const month_list *coming, int32_t today, month_coming_head *head);
void month_collect_past(const month_ask *ask, const month_list *coming, month_list *past, bool *extra_cut);
void month_merge_entries(rows *builder, const month_list *past, const month_list *coming, uint64_t due_bits);
void month_emit_after_month(rows *builder, const month_list *coming, int32_t chosen, uint64_t due_bits);
void month_emit_with_coming(rows *builder, const month_ask *ask, const month_list *coming, const month_coming_head *head);
void month_mark_due(const month_ask *ask, const month_list *coming, month_coming_head *head);
__attribute__((warn_unused_result)) bool month_due_is_marked(uint64_t due_bits, uint32_t index);
void month_emit_need(rows *builder, uint32_t due_nights);
void month_emit_entry_state(rows *builder, core_str_t state_words, bool is_due);
void month_emit_later_miss(rows *builder, bool is_due);

#endif
