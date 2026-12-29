#ifndef APPS_CLUB_FACE_LEAD_LEAD_H
#define APPS_CLUB_FACE_LEAD_LEAD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    LEAD_NAME_BYTES = 200,
    LEAD_LINE_BYTES = 260
};

typedef enum lead_shift_state {
    LEAD_SHIFT_UNKNOWN = 0,
    LEAD_SHIFT_NONE = 1,
    LEAD_SHIFT_BEFORE = 2,
    LEAD_SHIFT_RUNNING = 3,
    LEAD_SHIFT_OVER = 4
} lead_shift_state;

typedef struct lead_event {
    core_str_t name;
    core_str_t from;
    core_str_t until;
    core_str_t day_words;
    bool is_running;
    bool is_earlier;
    bool has_clock;
    uint8_t reserved[5];
    int64_t start_utc;
    int64_t now_utc;
} lead_event;

typedef struct lead_shift {
    core_str_t place;
    core_str_t from;
    core_str_t until;
    core_str_t other;
    uint8_t state;
    uint8_t reserved[7];
} lead_shift;

typedef struct lead_next {
    core_str_t name;
    core_str_t day_words;
    core_str_t from;
    core_str_t until;
    core_str_t full_day;
    int64_t in_days;
    bool has_full;
    bool has_days;
    uint8_t reserved[6];
} lead_next;

typedef struct lead_facts {
    lead_event event;
    lead_shift shift;
    lead_next next;
    core_str_t cancelled_name;
    uint32_t more;
    uint32_t over;
    bool events_known;
    uint8_t reserved[7];
} lead_facts;

__attribute__((warn_unused_result)) core_str_t lead_put_name(const lead_facts *facts, char room[LEAD_LINE_BYTES]);
__attribute__((warn_unused_result)) core_str_t lead_put_when(const lead_facts *facts, char room[LEAD_LINE_BYTES]);
__attribute__((warn_unused_result)) core_str_t lead_put_opens(const lead_facts *facts, char room[LEAD_LINE_BYTES]);
__attribute__((warn_unused_result)) core_str_t lead_put_first(const lead_facts *facts, char room[LEAD_LINE_BYTES]);
__attribute__((warn_unused_result)) core_str_t lead_put_cancelled(core_str_t name, char room[LEAD_LINE_BYTES]);
__attribute__((warn_unused_result)) core_str_t lead_put_second(const lead_facts *facts, char room[LEAD_LINE_BYTES]);

#endif
