#ifndef SYSTEMS_FRONT_NOTIFY_WATCHRULES_WATCHRULES_H
#define SYSTEMS_FRONT_NOTIFY_WATCHRULES_WATCHRULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/front/notify/watchbook/watchbook.h"

enum { WATCHRULES_NOT_KNOWN = -1, WATCHRULES_FULL_DAYS = 2, WATCHRULES_SUMS_DAY_S = 86400 };

enum {
    WATCHRULES_SLOW_BEGINS = 3,
    WATCHRULES_TURN_BEGINS = 3,
    WATCHRULES_OUTSIDE_BEGINS_MS = 60000,
    WATCHRULES_OUTSIDE_OVER_MS = 40000,
    WATCHRULES_OFFLINE_BEGINS_MS = 30000,
    WATCHRULES_OFFLINE_OVER_MS = 25000,
    WATCHRULES_GROWTH_BEGINS_BYTES = 80000000,
    WATCHRULES_GROWTH_OVER_BYTES = 65000000,
    WATCHRULES_ROOM_BEGINS_PERCENT = 80,
    WATCHRULES_ROOM_OVER_PERCENT = 75,
    WATCHRULES_FAILED_BEGINS = 5,
    WATCHRULES_FAILED_SHARE = 20
};

typedef struct watchrules_table {
    core_str_t name;
    uint32_t percent;
} watchrules_table;

typedef struct watchrules_figures {
    bool sums_known;
    uint32_t full_days;
    uint32_t slow_of_last;
    int64_t slow_ago_s;
    uint32_t long_turns_hour;
    uint32_t long_turns_six_hours;
    int64_t outside_ms_hour;
    int64_t outside_ms_most_of_four;
    uint32_t requests_hour;
    uint32_t failed_hour;
    uint32_t failed_four_hours;
    int64_t grown_today;
    int64_t grown_yesterday;
    int64_t offline_ms;
    const watchrules_table *tables;
    size_t table_count;
} watchrules_figures;

typedef struct watchrules_change {
    uint8_t rule;
    bool over;
    int64_t value;
    int64_t limit;
    core_str_t subject;
} watchrules_change;

__attribute__((warn_unused_result)) bool watchrules_next(const watchbook_state *book, const watchrules_figures *figures, watchrules_change *change);
__attribute__((warn_unused_result)) uint16_t watchrules_event(const watchrules_change *change, const uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES],
                                                              notify_watch *event);

#endif
