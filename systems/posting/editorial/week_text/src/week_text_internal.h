#ifndef SYSTEMS_POSTING_EDITORIAL_WEEK_TEXT_SRC_WEEK_TEXT_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_WEEK_TEXT_SRC_WEEK_TEXT_INTERNAL_H

#include "systems/posting/editorial/week_text/week_text.h"

typedef struct week_text_plan {
    uint8_t items[WEEK_TEXT_EVENTS_MAX];
    int32_t week_start;
    uint32_t count;
    uint32_t cancelled;
    uint8_t has_links;
    uint8_t reserved[3];
} week_text_plan;

typedef struct week_text_day {
    uint8_t weekday;
    uint8_t month;
    uint8_t day;
    uint8_t reserved;
} week_text_day;

__attribute__((warn_unused_result)) int32_t week_text_known_day(const post_local_date *date);
__attribute__((warn_unused_result)) bool week_text_day_of(const post_local_date *date, int32_t *day_out);
__attribute__((warn_unused_result)) bool week_text_day_parts(int32_t day_num, week_text_day *parts);
__attribute__((warn_unused_result)) int32_t week_text_night_of(const post_local_date *start);
__attribute__((warn_unused_result)) week_text_outcome week_text_collect(const week_text_ask *ask, week_text_plan *plan);
void week_text_sort(const week_text_event *events, uint8_t *items, uint32_t count);

#endif
