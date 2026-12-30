#ifndef LIB_IO_REQTIME_SUMS_TIMESUMS_H
#define LIB_IO_REQTIME_SUMS_TIMESUMS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/io/reqtime/row/timelife.h"
#include "lib/io/reqtime/row/timerow.h"
#include "lib/io/reqtime/row/timetap.h"

enum {
    TIMESUMS_NAMES = 320,
    TIMESUMS_CLASSES = 32,
    TIMESUMS_DAYS = 8,
    TIMESUMS_HOURS = 48,
    TIMESUMS_LAST = 50,
    TIMESUMS_ANSWERS = 1024,
    TIMESUMS_ANSWER_DAYS = 2,
    TIMESUMS_SLOW_US = 1000000,
    TIMESUMS_LONG_TURN_US = 500000,
    TIMESUMS_LONG_WAIT_US = 50000,
    TIMESUMS_GIVEN_UP_US = 18000000
};

typedef struct timesums_name {
    uint32_t number;
    char text[TIMEROW_NAME_BYTES];
    uint8_t text_bytes;
    uint8_t kind;
    bool used;
    uint8_t reserved;
} timesums_name;

typedef struct timesums_total {
    uint32_t count;
    uint32_t failed;
    uint32_t worst_us;
    uint32_t left;
    uint64_t whole_us;
    uint64_t wait_us;
    uint64_t own_us;
    uint64_t sync_us;
    uint64_t outside_us;
    uint64_t still_us;
    uint64_t send_us;
    uint64_t reader_us;
} timesums_total;

typedef struct timesums_taps {
    uint32_t count;
    uint32_t failed;
    uint32_t left;
    uint32_t slow;
    uint32_t unknown;
    uint32_t worst_us;
    uint64_t known_us;
    uint64_t server_us;
    uint32_t classes[TIMESUMS_CLASSES];
} timesums_taps;

typedef struct timesums_answers {
    int64_t day;
    uint32_t next;
    uint32_t reserved;
    int64_t numbers[TIMESUMS_ANSWERS];
    uint32_t server_us[TIMESUMS_ANSWERS];
} timesums_answers;

typedef struct timesums_day {
    int64_t day;
    uint64_t log_bytes;
    int64_t log_us;
    timesums_taps taps;
    timesums_total totals[TIMESUMS_NAMES];
    uint32_t classes[TIMESUMS_NAMES][TIMESUMS_CLASSES];
} timesums_day;

typedef struct timesums_hour {
    int64_t hour;
    uint64_t outside_us;
    uint32_t requests;
    uint32_t failed;
    uint32_t long_waits;
    uint32_t worst_wait_us;
    uint32_t long_turns;
    uint32_t slow;
    uint32_t left;
    uint32_t reserved;
} timesums_hour;

typedef struct timesums_life {
    timelife row;
    int64_t offline_us;
    int64_t seen_us;
    int64_t stopped_us;
    bool known;
    bool killed;
    uint8_t reserved[6];
} timesums_life;

typedef struct timesums {
    timesums_name names[TIMESUMS_NAMES];
    timesums_day days[TIMESUMS_DAYS];
    timesums_hour hours[TIMESUMS_HOURS];
    timesums_life life;
    timesums_answers answers[TIMESUMS_ANSWER_DAYS];
    int64_t slow_seen_us;
    uint64_t slow;
    uint32_t requests;
    uint32_t unnamed;
} timesums;

__attribute__((warn_unused_result)) bool timesums_is_asked(uint8_t kind);
void timesums_add(timesums *sums, const timerow *row);
void timesums_live(timesums *sums, const timelife *life);
void timesums_tap(timesums *sums, const timetap *tap);

__attribute__((warn_unused_result)) uint32_t timesums_class(uint32_t length_us);
__attribute__((warn_unused_result)) uint32_t timesums_border(uint32_t length_class);
__attribute__((warn_unused_result)) uint8_t timesums_day_bit(int64_t day);
__attribute__((warn_unused_result)) const timesums_day *timesums_day_of(const timesums *sums, int64_t day);
__attribute__((warn_unused_result)) const timesums_hour *timesums_hour_of(const timesums *sums, int64_t hour);
__attribute__((warn_unused_result)) uint32_t timesums_most(const timesums_day *day, uint32_t name, uint32_t of_hundred);
__attribute__((warn_unused_result)) uint32_t timesums_taps_most(const timesums_taps *taps, uint32_t of_hundred);
__attribute__((warn_unused_result)) uint32_t timesums_slow_count(const timesums *sums);
__attribute__((warn_unused_result)) bool timesums_grown(const timesums *sums, int64_t day, int64_t *bytes);

#endif
