#include "apps/club/clubd/watch/clubd_watch.h"

#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"

enum { MICROS_IN_MILLI = 1000, HOURS_SIX = 6, HOURS_FOUR = 4, HOUR_S = 3600, DAY_S = 86400, USUAL_DAYS = TIMESUMS_DAYS - 2, USUAL_MIDDLE = 2,
       PROGRAM_DIGITS = NOTIFY_WATCH_PROGRAM_BYTES * CORE_HEX_SIGNS_OF_BYTE };

static const int64_t MICROS = 1000000;
static const int64_t CLOCK_BEHIND_US = 60000000;

static watchrules_figure size_of_day(const timesums *sums, int64_t day) {
    const timesums_day *held = timesums_day_of(sums, day);
    if (held == NULL || held->log_bytes == 0 || held->log_bytes > INT64_MAX) return (watchrules_figure){0};
    return watchrules_known((int64_t)held->log_bytes);
}

static watchrules_figure grown_on(const timesums *sums, int64_t day) {
    const watchrules_figure before = size_of_day(sums, day - 1);
    const watchrules_figure after = size_of_day(sums, day);
    return before.known && after.known ? watchrules_known(after.value - before.value) : (watchrules_figure){0};
}

static watchrules_figure usual_growth(const timesums *sums, int64_t today) {
    int64_t sorted[USUAL_DAYS] = {0};
    for (int64_t count = 0; count < USUAL_DAYS; count++) {
        const watchrules_figure grown = grown_on(sums, today - 1 - count);
        int64_t place = count;
        if (!grown.known) return grown;
        for (; place > 0 && sorted[place - 1] > grown.value; place--) sorted[place] = sorted[place - 1];
        sorted[place] = grown.value;
    }
    return watchrules_known(sorted[USUAL_MIDDLE]);
}

static int64_t full_days(const timesums *sums, int64_t today) {
    int64_t count = 0;
    for (int64_t day = today - 1; day > today - TIMESUMS_DAYS; day--) count += timesums_day_of(sums, day) != NULL ? 1 : 0;
    return count == 0 ? 0 : count - 1;
}

static timesums_hour hour_back(const timesums *sums, int64_t hour) {
    const timesums_hour *held = timesums_hour_of(sums, hour);
    return held == NULL ? (timesums_hour){.hour = hour} : *held;
}

static int64_t outside_ms(const timesums_hour *hour) { return (int64_t)(hour->outside_us / MICROS_IN_MILLI); }

static void take_this_hour(const timesums *sums, int64_t now, watchrules_figures *figures) {
    const timesums_hour hour = hour_back(sums, now);
    figures->long_turns_hour = watchrules_known(hour.long_turns);
    figures->outside_ms_hour = watchrules_known(outside_ms(&hour));
    figures->requests_hour = watchrules_known(hour.requests);
    figures->failed_hour = watchrules_known(hour.failed);
}

static void take_four_hours(const timesums *sums, int64_t now, watchrules_figures *figures) {
    int64_t failed = 0;
    int64_t most = 0;
    for (int64_t back = 0; back < HOURS_FOUR; back++) {
        const timesums_hour hour = hour_back(sums, now - back);
        failed += hour.failed;
        most = outside_ms(&hour) > most ? outside_ms(&hour) : most;
    }
    figures->failed_four_hours = watchrules_known(failed);
    figures->outside_ms_most_of_four = watchrules_known(most);
}

static void take_six_hours(const timesums *sums, int64_t now, watchrules_figures *figures) {
    int64_t requests = 0;
    int64_t slow = 0;
    int64_t turns = 0;
    for (int64_t back = 0; back < HOURS_SIX; back++) {
        const timesums_hour hour = hour_back(sums, now - back);
        requests += hour.requests;
        slow += hour.slow;
        turns += hour.long_turns;
    }
    figures->requests_six_hours = watchrules_known(requests);
    figures->slow_six_hours = watchrules_known(slow);
    figures->long_turns_six_hours = watchrules_known(turns);
}

static void take_days(const timesums *sums, int64_t now_s, watchrules_figures *figures) {
    const int64_t today = now_s / DAY_S;
    figures->full_days = watchrules_known(full_days(sums, today));
    figures->grown_today = grown_on(sums, today);
    figures->grown_yesterday = grown_on(sums, today - 1);
    figures->grown_usual = usual_growth(sums, today);
}

void clubd_watch_figures(const clubd_watch_seen *seen, watchrules_figures *figures) {
    const timesums *sums = seen->sums;
    const int64_t now_s = seen->now_us / MICROS;
    *figures = (watchrules_figures){.now_us = seen->now_us, .sums_known = seen->sums_known && sums->life.seen_us <= seen->now_us + CLOCK_BEHIND_US,
                                    .tables = seen->rooms->groups, .table_count = seen->rooms->group_count};
    if (!figures->sums_known) return;
    figures->slow_of_last = watchrules_known(timesums_slow_count(sums));
    if (sums->slow_seen_us > 0) figures->slow_ago_s = watchrules_known(now_s - sums->slow_seen_us / MICROS);
    if (sums->life.known) figures->offline_ms = watchrules_known(sums->life.offline_us / MICROS_IN_MILLI);
    take_days(sums, now_s, figures);
    take_this_hour(sums, now_s / HOUR_S, figures);
    take_four_hours(sums, now_s / HOUR_S, figures);
    take_six_hours(sums, now_s / HOUR_S, figures);
}

static void program_of(core_str_t digits, uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES]) {
    const core_str_t first = {.ptr = digits.ptr, .len = digits.len < PROGRAM_DIGITS ? digits.len : PROGRAM_DIGITS};
    if (!core_hex_read(program, first, NOTIFY_WATCH_PROGRAM_BYTES)) memset(program, 0, NOTIFY_WATCH_PROGRAM_BYTES);
}

static bool clubd_watch_next(root_watch_look *look) {
    watchrules_figures figures;
    watchrules_change change;
    notify_watch event;
    uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES];
    clubd_watch_figures(&(clubd_watch_seen){.sums = look->sums, .rooms = look->room, .now_us = look->now_us, .sums_known = look->sums_known}, &figures);
    if (!watchrules_next(look->state, &figures, &change) || sizeof event + change.subject.len > look->capacity) return false;
    program_of(look->program, program);
    look->kind = watchrules_event(&change, program, &event);
    memcpy(look->payload, &event, sizeof event);
    if (change.subject.len > 0) memcpy(look->payload + sizeof event, change.subject.ptr, change.subject.len);
    look->length = core_at_most_u32(sizeof event + change.subject.len, look->capacity);
    return true;
}

const root_watch_plan clubd_watch_plan = {.selector = "notify.watch",
                                          .state_bytes = sizeof(watchbook_state),
                                          .room_bytes = sizeof(clubd_watch_rooms),
                                          .piece = clubd_watch_piece,
                                          .next = clubd_watch_next};
