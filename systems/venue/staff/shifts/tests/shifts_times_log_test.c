#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

enum { LOG_EVENTS = 4, LOG_SHORT_BYTES = 8 };

static shifts_roster log_before;

static bool log_set(uint32_t number, int64_t start_utc) {
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + BENCH_HOUR, .brand = 1, .status = 1, .kind = 1};
    shifts_bench_id(event.event_id, number);
    return shifts_bench_fold(BENCH_CALENDAR_EVENT_SET, &event, sizeof event);
}

static bool log_remove(uint32_t number) {
    calendar_drop_event event;
    shifts_bench_id(event.event_id, number);
    return shifts_bench_fold(BENCH_CALENDAR_EVENT_REMOVED, &event, sizeof event);
}

static bool log_changed(void) {
    if (!log_remove(1) || !log_remove(2) || !log_set(3, shifts_bench_start(9)) || !log_remove(3)) return false;
    return log_remove(4) && log_set(4, shifts_bench_start(4));
}

static bool log_written(bool with_calendar) {
    bool every = shifts_bench_reset() && bench_positions();
    for (uint32_t number = 1; number <= LOG_EVENTS; number++) {
        if (with_calendar) every = log_set(number, shifts_bench_start(number)) && every;
        every = bench_row(number, (shifts_place){BENCH_BARMAN, 1}, 0, BENCH_ALEX) && every;
    }
    every = bench_frozen(1, 0, shifts_bench_start(1), shifts_bench_start(1) + BENCH_HOUR) && every;
    return with_calendar ? log_changed() && every : every;
}

static uint8_t log_known(uint32_t number, int64_t *start_utc) {
    uint8_t identity[STAFF_ID_BYTES];
    venue_calendar_span span;
    shifts_bench_id(identity, number);
    uint8_t known = shifts_last_times(bench_roster(), identity, &span);
    *start_utc = span.from_utc;
    return known;
}

static void t_a_full_replay_knows_the_same_nights(ctest_t *test) {
    int64_t start_utc = 0;
    CHECK(test, log_written(true));
    memcpy(&log_before, bench_roster(), sizeof log_before);
    CHECK_EQ_I64(test, evtest_kit_refold(shifts_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_roster(), sizeof log_before, &log_before, sizeof log_before);
    CHECK(test, log_known(1, &start_utc) == SHIFTS_NIGHT_UNKNOWN);
    CHECK(test, log_known(2, &start_utc) == SHIFTS_NIGHT_KNOWN && start_utc == shifts_bench_start(2));
    CHECK(test, log_known(3, &start_utc) == SHIFTS_NIGHT_KNOWN && start_utc == shifts_bench_start(9));
}

static void t_the_calendar_records_change_nothing_but_the_table(ctest_t *test) {
    CHECK(test, log_written(false));
    memcpy(&log_before, bench_roster(), sizeof log_before);
    CHECK(test, log_written(true));
    CHECK_EQ_MEM(test, bench_roster(), offsetof(shifts_roster, time), &log_before, offsetof(shifts_roster, time));
    CHECK_EQ_U64(test, bench_roster()->n_events, log_before.n_events);
    CHECK_EQ_U64(test, bench_roster()->n_notes, log_before.n_notes);
    CHECK_EQ_U64(test, bench_roster()->n_rejected, log_before.n_rejected);
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, log_before.n_unapplied);
}

static void t_a_calendar_record_that_is_too_short_changes_nothing(ctest_t *test) {
    static const unsigned char broken[LOG_SHORT_BYTES] = {0xE7};
    CHECK(test, log_written(true));
    memcpy(&log_before, bench_roster(), sizeof log_before);
    (void)shifts_bench_fold(BENCH_CALENDAR_EVENT_SET, broken, sizeof broken);
    (void)shifts_bench_fold(BENCH_CALENDAR_EVENT_REMOVED, broken, sizeof broken);
    CHECK_EQ_MEM(test, bench_roster(), sizeof log_before, &log_before, sizeof log_before);
}

CTEST_SUITE("shifts_times_log", {"a_full_replay_knows_the_same_nights", t_a_full_replay_knows_the_same_nights},
            {"the_calendar_records_change_nothing_but_the_table", t_the_calendar_records_change_nothing_but_the_table},
            {"a_calendar_record_that_is_too_short_changes_nothing", t_a_calendar_record_that_is_too_short_changes_nothing})
