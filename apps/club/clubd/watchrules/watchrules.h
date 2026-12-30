#ifndef APPS_CLUB_CLUBD_WATCHRULES_WATCHRULES_H
#define APPS_CLUB_CLUBD_WATCHRULES_WATCHRULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/front/shared/watchbook/watchbook.h"

enum {
    WATCHRULES_FULL_DAYS = 2,
    WATCHRULES_SLOW_BEGINS = 3,
    WATCHRULES_SLOW_SHARE = 50,
    WATCHRULES_SLOW_LATELY_S = 21600,
    WATCHRULES_TURN_BEGINS = 3,
    WATCHRULES_OUTSIDE_BEGINS_MS = 180000,
    WATCHRULES_OUTSIDE_OVER_MS = 120000,
    WATCHRULES_OFFLINE_BEGINS_MS = 15000,
    WATCHRULES_OFFLINE_OVER_MS = 10000,
    WATCHRULES_GROWTH_BEGINS_BYTES = 80000000,
    WATCHRULES_GROWTH_OVER_BYTES = 65000000,
    WATCHRULES_GROWTH_BEGINS_PARTS = 8,
    WATCHRULES_GROWTH_USUAL_PARTS = 5,
    WATCHRULES_GROWTH_USUAL_S = 604800,
    WATCHRULES_ROOM_BEGINS_PERCENT = 80,
    WATCHRULES_ROOM_OVER_PERCENT = 75,
    WATCHRULES_ROOM_OPEN = WATCHBOOK_OPEN - NOTIFY_WATCH_RULE_LAST + 1,
    WATCHRULES_FAILED_BEGINS = 5,
    WATCHRULES_FAILED_SHARE = 100,
    WATCHRULES_OPEN_LEAST_S = 21600,
    WATCHRULES_EVENTS_A_DAY = WATCHBOOK_OPEN * 2 * 86400 / WATCHRULES_OPEN_LEAST_S
};

typedef struct watchrules_figure {
    int64_t value;
    bool known;
} watchrules_figure;

typedef struct watchrules_table {
    core_str_t name;
    watchrules_figure percent;
} watchrules_table;

typedef struct watchrules_figures {
    int64_t now_us;
    bool sums_known;
    watchrules_figure full_days;
    watchrules_figure slow_of_last;
    watchrules_figure slow_ago_s;
    watchrules_figure slow_six_hours;
    watchrules_figure requests_six_hours;
    watchrules_figure long_turns_hour;
    watchrules_figure long_turns_six_hours;
    watchrules_figure outside_ms_hour;
    watchrules_figure outside_ms_most_of_four;
    watchrules_figure requests_hour;
    watchrules_figure failed_hour;
    watchrules_figure failed_four_hours;
    watchrules_figure grown_today;
    watchrules_figure grown_yesterday;
    watchrules_figure grown_usual;
    watchrules_figure offline_ms;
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

__attribute__((warn_unused_result)) watchrules_figure watchrules_known(int64_t value);
__attribute__((warn_unused_result)) bool watchrules_next(const watchbook_state *book, const watchrules_figures *figures, watchrules_change *change);
__attribute__((warn_unused_result)) uint16_t watchrules_event(const watchrules_change *change, const uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES],
                                                              notify_watch *event);

#endif
