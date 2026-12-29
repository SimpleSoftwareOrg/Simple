#ifndef APPS_CLUB_FACE_MONTH_TESTS_MONTH_KIT_H
#define APPS_CLUB_FACE_MONTH_TESTS_MONTH_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/month/month.h"

enum { MONTH_KIT_ROWS = 64, MONTH_KIT_ID_BYTES = 48, MONTH_KIT_WORD_BYTES = 24, MONTH_KIT_TITLE_BYTES = 224 };

typedef struct month_kit_row {
    const char *event;
    const char *title;
    const char *state;
    const char *link;
    int32_t day;
    uint8_t reserved[4];
} month_kit_row;

typedef struct month_kit_rows {
    const month_kit_row *rows;
    uint32_t count;
    uint32_t rest;
} month_kit_rows;

typedef struct month_kit_ask {
    const month_kit_rows *coming;
    const month_kit_rows *past;
    const month_kit_rows *due;
    int64_t now_utc;
    uint8_t coming_state;
    uint8_t past_state;
    uint8_t due_state;
    bool coming_cut;
    bool past_cut;
    uint8_t reserved[3];
} month_kit_ask;

typedef struct month_kit_night {
    char event[MONTH_KIT_ID_BYTES];
    char title[MONTH_KIT_TITLE_BYTES];
    char title_short[MONTH_KIT_TITLE_BYTES];
    char day[MONTH_KIT_WORD_BYTES];
    char start[MONTH_KIT_WORD_BYTES];
    char state[MONTH_KIT_WORD_BYTES];
    char due[MONTH_KIT_WORD_BYTES];
    char link[MONTH_KIT_WORD_BYTES];
} month_kit_night;

typedef struct month_kit_view {
    char coming_count[MONTH_KIT_WORD_BYTES];
    char coming_cut[MONTH_KIT_WORD_BYTES];
    char due_count[MONTH_KIT_WORD_BYTES];
    char today[MONTH_KIT_WORD_BYTES];
    char chosen[MONTH_KIT_WORD_BYTES];
    char past[MONTH_KIT_WORD_BYTES];
    month_kit_night entries[MONTH_KIT_ROWS];
    month_kit_night later[MONTH_KIT_ROWS];
    uint32_t entry_count;
    uint32_t later_count;
    uint32_t outer_count;
    uint8_t reserved[4];
} month_kit_view;

extern month_kit_view month_kit_seen;

__attribute__((warn_unused_result)) int32_t month_kit_day(const char *iso);
__attribute__((warn_unused_result)) int64_t month_kit_utc(const char *iso, int32_t hour, int32_t minute);
__attribute__((warn_unused_result)) month_kit_row month_kit_make(const char *event, const char *title, const char *iso, const char *state);
__attribute__((warn_unused_result)) const char *month_kit_numbered(const char *word, uint32_t number);
__attribute__((warn_unused_result)) const char *month_kit_iso(int32_t day);
__attribute__((warn_unused_result)) rows_table month_kit_list(const char *list);
__attribute__((warn_unused_result)) bool month_kit_run(const month_kit_ask *asked);
__attribute__((warn_unused_result)) bool month_kit_run_both(const month_kit_rows *coming, const month_kit_rows *past, int64_t now_utc);

#endif
