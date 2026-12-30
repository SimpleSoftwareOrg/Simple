#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_WHEN_POSTING_WHEN_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_WHEN_POSTING_WHEN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

enum {
    POSTING_WHEN_DAY_BYTES = sizeof "Wednesday, 30 September 65535" - 1u,
    POSTING_WHEN_TIME_BYTES = POSTING_WHEN_DAY_BYTES + sizeof " at 23:59" - 1u
};

enum {
    POSTING_WHEN_FORM_RHYTHM = 0,
    POSTING_WHEN_FORM_LOCAL = 1,
    POSTING_WHEN_FORM_NOW = 2,
    POSTING_WHEN_FORM_UTC = 3
};

enum {
    POSTING_WHEN_OK = 0,
    POSTING_WHEN_BAD_TEXT = 1,
    POSTING_WHEN_NO_CLOCK = 2,
    POSTING_WHEN_NO_ZONE = 3,
    POSTING_WHEN_NO_RHYTHM = 4,
    POSTING_WHEN_SKIPPED_HOUR = 5,
    POSTING_WHEN_DOUBLE_HOUR = 6,
    POSTING_WHEN_PAST = 7,
    POSTING_WHEN_AFTER_START = 8,
    POSTING_WHEN_QUIET_DAY = 9,
    POSTING_WHEN_DAY_FULL = 10,
    POSTING_WHEN_NO_TIME_LEFT = 11,
    POSTING_WHEN_TOO_MANY = 12
};

enum {
    POSTING_WHEN_CLOSED_UNKNOWN = 0,
    POSTING_WHEN_CLOSED_SENT = 1,
    POSTING_WHEN_CLOSED_ONLINE = 2
};

enum {
    POSTING_WHEN_PLAN_NONE = 0,
    POSTING_WHEN_PLAN_HELD = 1,
    POSTING_WHEN_PLAN_TIME = 2,
    POSTING_WHEN_PLAN_NO_TIME = 3,
    POSTING_WHEN_PLAN_RHYTHM = 4
};

enum {
    POSTING_WHEN_PROMISE_GOES = 0,
    POSTING_WHEN_PROMISE_PLANNED = 1,
    POSTING_WHEN_PROMISE_NOT = 2
};

typedef struct posting_when_moment {
    int64_t utc;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t weekday;
    uint8_t is_local;
} posting_when_moment;

typedef struct posting_when_promise {
    posting_when_moment leaves;
    core_str_t words;
    uint8_t kind;
    uint8_t is_later;
    uint8_t reserved[6];
} posting_when_promise;

typedef struct posting_when_answer {
    posting_when_moment due;
    posting_when_moment other;
    posting_when_moment start;
    posting_when_moment next;
    int64_t now_utc;
    uint32_t day_posts;
    uint16_t day_limit;
    uint8_t outcome;
    uint8_t has_next;
    uint8_t now_works;
    uint8_t form;
    uint8_t reserved[6];
    const posting_when_promise *promise;
} posting_when_answer;

typedef struct posting_when_plan {
    posting_when_moment leaves;
    posting_when_moment whole_week;
    uint16_t approved;
    uint16_t total;
    uint8_t kind;
    uint8_t has_whole_week;
    uint8_t reserved[2];
} posting_when_plan;

typedef struct posting_when_place {
    core_str_t title;
    core_str_t channel_name;
    uint8_t channel;
    uint8_t mode;
    uint8_t reserved[6];
} posting_when_place;

__attribute__((warn_unused_result)) bool posting_when_read(core_str_t text, posting_when_moment *out);
void posting_when_put_time(posting_view_buf *buf, const posting_when_moment *moment);
void posting_when_put_day(posting_view_buf *buf, const posting_when_moment *moment);
void posting_when_put_held(posting_view_buf *buf, uint32_t approved, uint32_t total);
void posting_when_put_plan(posting_view_buf *buf, const posting_when_plan *plan);
void posting_when_put_proposed(posting_view_buf *buf, const posting_when_plan *plan);
void posting_when_put_row(posting_view_buf *buf, const posting_when_plan *plan);
void posting_when_put_channel(posting_view_buf *buf, const posting_when_place *place);
void posting_when_say(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer);
__attribute__((warn_unused_result)) bool posting_when_say_late(posting_view_buf *buf, const posting_when_answer *answer, uint32_t limit_s);
__attribute__((warn_unused_result)) bool posting_when_too_late(posting_view_buf *buf, const posting_when_answer *answer, uint32_t limit_s);
void posting_when_say_state(posting_view_buf *buf, uint8_t state, uint8_t reason);
void posting_when_say_closed(posting_view_buf *buf, uint8_t way, const posting_when_moment *due);

#endif
