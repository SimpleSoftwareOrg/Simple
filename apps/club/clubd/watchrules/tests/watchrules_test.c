#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/shared/watchbook/tests/watchbook_kit.h"
#include "apps/club/clubd/watchrules/watchrules.h"

static const uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES] = {0xab, 1, 2, 3, 4, 5};
static const watchrules_table ordinary_tables[] = {{{"a.book rows", 11}, 74}, {{"b.book rows", 11}, 2}};

static watchrules_figures ordinary_day(void) {
    return (watchrules_figures){.sums_known = true, .full_days = 7, .slow_of_last = 2, .slow_ago_s = 7200, .long_turns_hour = 0,
                                .outside_ms_hour = 29000, .outside_ms_most_of_four = 29000, .requests_hour = 40, .failed_hour = 1,
                                .failed_four_hours = 2, .grown_today = 56000000, .grown_yesterday = 50000000, .offline_ms = 27000,
                                .tables = ordinary_tables, .table_count = 2};
}

static uint32_t told(watchbook_state *book, const watchrules_figures *figures, int64_t time_us) {
    watchrules_change change;
    uint32_t count = 0;
    while (watchrules_next(book, figures, &change)) {
        notify_watch event;
        const uint16_t kind = watchrules_event(&change, program, &event);
        watchbook_kit_fold(book, &(ev_head){.kind = kind, .time_us = time_us}, &event, change.subject);
        if (++count > 100u) return count;
    }
    return count;
}

typedef struct begun {
    uint8_t rule;
    int64_t value;
} begun;

static void check_begins_once(ctest_t *test, watchbook_state *book, const watchrules_figures *figures, begun first) {
    const watchbook_row *row;
    CHECK_EQ_U64(test, told(book, figures, 5), 1);
    CHECK_EQ_U64(test, told(book, figures, 6), 0);
    row = watchbook_open_at(book, 0);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->rule, first.rule);
    CHECK_EQ_I64(test, row->value, first.value);
    CHECK_EQ_U64(test, row->program[0], 0xab);
    CHECK_EQ_U64(test, book->unapplied, 0);
}

static void check_stays_then_ends(ctest_t *test, watchbook_state *book, const watchrules_figures *between, const watchrules_figures *well) {
    CHECK_EQ_U64(test, told(book, between, 7), 0);
    CHECK_EQ_U64(test, book->open_count, 1);
    CHECK_EQ_U64(test, told(book, well, 8), 1);
    CHECK_EQ_U64(test, book->open_count, 0);
    CHECK_EQ_U64(test, book->past_count, 1);
    CHECK_EQ_U64(test, told(book, well, 9), 0);
}

static void t_an_ordinary_day_tells_nothing(ctest_t *test) {
    watchbook_state book = {0};
    const watchrules_figures day = ordinary_day();
    CHECK_EQ_U64(test, told(&book, &day, 1), 0);
}

static void t_slow(ctest_t *test) {
    watchbook_state book = {0};
    watchrules_figures day = ordinary_day();
    watchrules_figures between = ordinary_day();
    watchrules_figures well = ordinary_day();
    day.slow_of_last = 3;
    between.slow_of_last = 1;
    well.slow_of_last = 0;
    day.full_days = 1;
    CHECK_EQ_U64(test, told(&book, &day, 1), 0);
    day.full_days = 2;
    check_begins_once(test, &book, &day, (begun){.rule = NOTIFY_WATCH_SLOW, .value = 3});
    check_stays_then_ends(test, &book, &between, &well);
}

static void t_slow_ends_a_day_after_the_last_one(ctest_t *test) {
    watchbook_state book = {0};
    watchrules_figures day = ordinary_day();
    day.slow_of_last = 3;
    CHECK_EQ_U64(test, told(&book, &day, 1), 1);
    day.slow_ago_s = WATCHRULES_SUMS_DAY_S - 1;
    CHECK_EQ_U64(test, told(&book, &day, 2), 0);
    day.slow_ago_s = WATCHRULES_SUMS_DAY_S;
    CHECK_EQ_U64(test, told(&book, &day, 3), 1);
    CHECK_EQ_U64(test, book.open_count, 0);
}

static void t_turn(ctest_t *test) {
    watchbook_state book = {0};
    watchrules_figures day = ordinary_day();
    watchrules_figures between = ordinary_day();
    const watchrules_figures well = ordinary_day();
    day.long_turns_hour = 3;
    day.long_turns_six_hours = 3;
    between.long_turns_six_hours = 3;
    check_begins_once(test, &book, &day, (begun){.rule = NOTIFY_WATCH_TURN, .value = 3});
    check_stays_then_ends(test, &book, &between, &well);
}

static void t_outside(ctest_t *test) {
    watchbook_state book = {0};
    watchrules_figures day = ordinary_day();
    watchrules_figures between = ordinary_day();
    const watchrules_figures well = ordinary_day();
    day.outside_ms_hour = 60001;
    day.outside_ms_most_of_four = 60001;
    between.outside_ms_most_of_four = 40000;
    check_begins_once(test, &book, &day, (begun){.rule = NOTIFY_WATCH_OUTSIDE, .value = 60001});
    CHECK_EQ_I64(test, book.open[0].limit, 60000);
    check_stays_then_ends(test, &book, &between, &well);
}

static void t_offline(ctest_t *test) {
    watchbook_state book = {0};
    watchrules_figures day = ordinary_day();
    watchrules_figures between = ordinary_day();
    watchrules_figures well = ordinary_day();
    day.offline_ms = 30001;
    between.offline_ms = WATCHRULES_NOT_KNOWN;
    well.offline_ms = 24999;
    check_begins_once(test, &book, &day, (begun){.rule = NOTIFY_WATCH_OFFLINE, .value = 30001});
    check_stays_then_ends(test, &book, &between, &well);
}

static void t_growth(ctest_t *test) {
    watchbook_state book = {0};
    watchrules_figures day = ordinary_day();
    watchrules_figures between = ordinary_day();
    const watchrules_figures well = ordinary_day();
    day.grown_today = 80000001;
    between.grown_today = 1000;
    between.grown_yesterday = 90000000;
    check_begins_once(test, &book, &day, (begun){.rule = NOTIFY_WATCH_GROWTH, .value = 80000001});
    check_stays_then_ends(test, &book, &between, &well);
}

static void t_failed(ctest_t *test) {
    watchbook_state book = {0};
    watchrules_figures day = ordinary_day();
    const watchrules_figures between = ordinary_day();
    watchrules_figures well = ordinary_day();
    day.failed_hour = 5;
    day.requests_hour = 100;
    CHECK_EQ_U64(test, told(&book, &day, 1), 0);
    day.requests_hour = 99;
    day.full_days = 1;
    CHECK_EQ_U64(test, told(&book, &day, 1), 0);
    day.full_days = 2;
    well.failed_four_hours = 0;
    check_begins_once(test, &book, &day, (begun){.rule = NOTIFY_WATCH_FAILED, .value = 5});
    check_stays_then_ends(test, &book, &between, &well);
}

static void t_room(ctest_t *test) {
    watchbook_state book = {0};
    watchrules_table tables[] = {{{"a.book rows", 11}, 80}, {{"b.book rows", 11}, 79}};
    watchrules_figures day = ordinary_day();
    watchrules_figures between = ordinary_day();
    watchrules_figures not_counted = ordinary_day();
    const watchrules_table less[] = {{{"a.book rows", 11}, 75}, {{"b.book rows", 11}, 79}};
    const watchrules_figures well = ordinary_day();
    day.tables = tables;
    between.tables = less;
    not_counted.table_count = 0;
    check_begins_once(test, &book, &day, (begun){.rule = NOTIFY_WATCH_ROOM, .value = 80});
    CHECK(test, core_str_eq(watchbook_subject(&book.open[0]), core_str_from_cstr("a.book rows")));
    CHECK_EQ_U64(test, told(&book, &not_counted, 6), 0);
    check_stays_then_ends(test, &book, &between, &well);
}

static void t_a_table_that_is_gone_ends_its_alarm(ctest_t *test) {
    watchbook_state book = {0};
    const watchrules_table full[] = {{{"old.book rows", 13}, 90}};
    watchrules_figures day = ordinary_day();
    const watchrules_figures later = ordinary_day();
    day.tables = full;
    day.table_count = 1;
    CHECK_EQ_U64(test, told(&book, &day, 1), 1);
    CHECK_EQ_U64(test, told(&book, &later, 2), 1);
    CHECK_EQ_U64(test, book.open_count, 0);
}

static void t_nothing_is_judged_before_the_sums_are_there(ctest_t *test) {
    watchbook_state book = {0};
    watchrules_figures day = ordinary_day();
    day.offline_ms = 90000;
    CHECK_EQ_U64(test, told(&book, &day, 1), 1);
    day = (watchrules_figures){.offline_ms = WATCHRULES_NOT_KNOWN};
    CHECK_EQ_U64(test, told(&book, &day, 2), 0);
    CHECK_EQ_U64(test, book.open_count, 1);
}

static void t_a_full_book_begins_nothing_and_ends_all_the_same(ctest_t *test) {
    static watchrules_table tables[WATCHBOOK_OPEN + 4];
    static char names[WATCHBOOK_OPEN + 4][16];
    watchbook_state book = {0};
    watchrules_figures day = ordinary_day();
    for (uint32_t index = 0; index < WATCHBOOK_OPEN + 4; index++) {
        snprintf(names[index], sizeof names[index], "table %u", index);
        tables[index] = (watchrules_table){.name = core_str_from_cstr(names[index]), .percent = 99};
    }
    day.tables = tables;
    day.table_count = WATCHBOOK_OPEN + 4;
    CHECK_EQ_U64(test, told(&book, &day, 1), WATCHBOOK_OPEN);
    CHECK_EQ_U64(test, book.unapplied, 0);
    tables[0].percent = 10;
    CHECK_EQ_U64(test, told(&book, &day, 2), 2);
    CHECK_EQ_U64(test, book.open_count, WATCHBOOK_OPEN);
}

CTEST_SUITE("watchrules", {"an_ordinary_day_tells_nothing", t_an_ordinary_day_tells_nothing}, {"slow", t_slow},
            {"slow_ends_a_day_after_the_last_one", t_slow_ends_a_day_after_the_last_one}, {"turn", t_turn}, {"outside", t_outside},
            {"offline", t_offline}, {"growth", t_growth}, {"failed", t_failed}, {"room", t_room},
            {"a_table_that_is_gone_ends_its_alarm", t_a_table_that_is_gone_ends_its_alarm},
            {"nothing_is_judged_before_the_sums_are_there", t_nothing_is_judged_before_the_sums_are_there},
            {"a_full_book_begins_nothing_and_ends_all_the_same", t_a_full_book_begins_nothing_and_ends_all_the_same})
