#ifndef SYSTEMS_POSTING_SHARED_POSTING_LAST_LOOK_POSTING_LAST_LOOK_H
#define SYSTEMS_POSTING_SHARED_POSTING_LAST_LOOK_POSTING_LAST_LOOK_H

#include <stdbool.h>
#include <stdint.h>

enum { POSTING_LAST_LOOK_CHANNELS = 16, POSTING_LAST_LOOK_DATES = 64, POSTING_LAST_LOOK_WEEKDAYS = 7 };

typedef enum posting_stay {
    POSTING_STAY_NOT = 0,
    POSTING_STAY_OFF = 1,
    POSTING_STAY_LATE = 2,
    POSTING_STAY_QUIET = 3,
    POSTING_STAY_ONLINE = 4
} posting_stay;

typedef struct posting_last_look_date {
    uint64_t order;
    int32_t local_day;
    uint8_t is_used;
    uint8_t reserved[3];
} posting_last_look_date;

typedef struct posting_last_look_channel {
    uint64_t weekday_order[POSTING_LAST_LOOK_WEEKDAYS];
    uint8_t quiet_weekdays;
    uint8_t is_switched_off;
    uint8_t is_disabled;
    uint8_t reserved[5];
} posting_last_look_channel;

typedef struct posting_last_look_book {
    posting_last_look_channel channels[POSTING_LAST_LOOK_CHANNELS];
    posting_last_look_date dates[POSTING_LAST_LOOK_DATES];
    uint32_t missed_limit_s;
    uint8_t reserved[4];
} posting_last_look_book;

typedef struct posting_last_look_post {
    uint64_t order;
    int64_t due_utc;
    int32_t due_day;
    int32_t today;
    uint8_t channel;
    uint8_t reserved[7];
} posting_last_look_post;

void posting_last_look_switch(posting_last_look_book *book, uint8_t channel, bool is_on);
void posting_last_look_enabled(posting_last_look_book *book, uint8_t channel, bool is_enabled);
void posting_last_look_limit(posting_last_look_book *book, uint32_t limit_s);
void posting_last_look_date_quiet(posting_last_look_book *book, int32_t local_day, uint64_t order);
void posting_last_look_date_open(posting_last_look_book *book, int32_t local_day);
void posting_last_look_weekdays(posting_last_look_book *book, uint8_t channel, uint8_t quiet_weekdays, uint64_t order);
__attribute__((warn_unused_result)) posting_stay posting_last_look_why(const posting_last_look_book *book, const posting_last_look_post *post, int64_t now_utc);

#endif
