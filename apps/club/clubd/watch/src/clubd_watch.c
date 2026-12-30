#include "apps/club/clubd/watch/clubd_watch.h"

#include <string.h>

#include "lib/base/core/narrow.h"

enum { MICROS_IN_MILLI = 1000, HOURS_TURN = 6, HOURS_WELL = 4, NIBBLE_BITS = 4, LETTERS = 10, HOUR_S = 3600, DAY_S = 86400 };

static const int64_t MICROS = 1000000;

static int64_t size_of_day(const timesums *sums, int64_t day) {
    const timesums_day *held = timesums_day_of(sums, day);
    if (held == NULL || held->log_bytes == 0 || held->log_bytes > INT64_MAX) return WATCHRULES_NOT_KNOWN;
    return (int64_t)held->log_bytes;
}

static int64_t grown_on(const timesums *sums, int64_t day) {
    const int64_t before = size_of_day(sums, day - 1);
    const int64_t after = size_of_day(sums, day);
    return before < 0 || after < before ? WATCHRULES_NOT_KNOWN : after - before;
}

static uint32_t full_days(const timesums *sums, int64_t today) {
    uint32_t count = 0;
    for (int64_t day = today - 1; day > today - TIMESUMS_DAYS; day--) count += timesums_day_of(sums, day) != NULL ? 1u : 0u;
    return count == 0u ? 0u : count - 1u;
}

static void take_hours(const timesums *sums, int64_t now, watchrules_figures *figures) {
    for (int64_t back = 0; back < HOURS_TURN; back++) {
        const timesums_hour *hour = timesums_hour_of(sums, now - back);
        int64_t outside_ms;
        if (hour == NULL) continue;
        outside_ms = (int64_t)(hour->outside_us / MICROS_IN_MILLI);
        figures->long_turns_six_hours += hour->long_turns;
        if (back < HOURS_WELL) figures->failed_four_hours += hour->failed;
        if (back < HOURS_WELL && outside_ms > figures->outside_ms_most_of_four) figures->outside_ms_most_of_four = outside_ms;
        if (back > 0) continue;
        figures->long_turns_hour = hour->long_turns;
        figures->outside_ms_hour = outside_ms;
        figures->requests_hour = hour->requests;
        figures->failed_hour = hour->failed;
    }
}

void clubd_watch_figures(const timesums *sums, bool sums_known, int64_t now_us, watchrules_figures *figures) {
    const int64_t now_s = now_us / MICROS;
    const int64_t today = now_s / DAY_S;
    const clubd_watch_rooms *rooms = clubd_watch_rooms_of();
    *figures = (watchrules_figures){.sums_known = sums_known, .tables = rooms->tables, .table_count = rooms->count,
                                    .full_days = full_days(sums, today), .slow_of_last = timesums_slow_count(sums),
                                    .slow_ago_s = sums->slow_seen_us > 0 ? now_s - sums->slow_seen_us / MICROS : WATCHRULES_NOT_KNOWN,
                                    .grown_today = grown_on(sums, today), .grown_yesterday = grown_on(sums, today - 1),
                                    .offline_ms = sums->life.known ? sums->life.offline_us / MICROS_IN_MILLI : WATCHRULES_NOT_KNOWN};
    if (figures->slow_ago_s < 0 && sums->slow_seen_us > 0) figures->slow_ago_s = 0;
    take_hours(sums, now_s / HOUR_S, figures);
}

static uint8_t digit_of(char letter) {
    if (letter >= '0' && letter <= '9') return (uint8_t)(letter - '0');
    return letter >= 'a' && letter <= 'f' ? (uint8_t)(letter - 'a' + LETTERS) : 0;
}

static void program_of(core_str_t digits, uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES]) {
    memset(program, 0, NOTIFY_WATCH_PROGRAM_BYTES);
    for (size_t place = 0; place < digits.len && place < NOTIFY_WATCH_PROGRAM_BYTES * 2u; place++) {
        const uint32_t digit = digit_of(digits.ptr[place]);
        program[place / 2u] |= (place % 2u == 0u ? digit << NIBBLE_BITS : digit) & UINT8_MAX;
    }
}

static bool clubd_watch_next(root_watch_look *look) {
    watchrules_figures figures;
    watchrules_change change;
    notify_watch event;
    uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES];
    clubd_watch_figures(look->sums, look->sums_known, look->now_us, &figures);
    if (!watchrules_next(look->state, &figures, &change) || sizeof event + change.subject.len > look->capacity) return false;
    program_of(look->program, program);
    look->kind = watchrules_event(&change, program, &event);
    memcpy(look->payload, &event, sizeof event);
    if (change.subject.len > 0) memcpy(look->payload + sizeof event, change.subject.ptr, change.subject.len);
    look->length = (sizeof event + change.subject.len) & UINT32_MAX;
    return true;
}

const root_watch_plan clubd_watch_plan = {.selector = "notify.watch",
                                          .state_bytes = sizeof(watchbook_state),
                                          .piece = clubd_watch_piece,
                                          .next = clubd_watch_next};
