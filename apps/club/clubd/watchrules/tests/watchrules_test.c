#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/shared/watchbook/tests/watchbook_kit.h"
#include "apps/club/clubd/watchrules/watchrules.h"

enum { MINUTES_OF_DAY = 1440, HOURS_OF_DAY = 24, WORST_DAYS = 3, WORST_TABLES = 60, EVENTS_MOST = 4096, CALLS_MOST = 100, NAME_BYTES = 16 };

static const int64_t MEGA = 1000000;
static const int64_t HOUR_US = 3600000000;
static const int64_t MINUTE_US = 60000000;
static const int64_t MORNING_US = 1000 * INT64_C(86400000000);
static const uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES] = {0xab, 1, 2, 3, 4, 5};
static const watchrules_table ordinary_tables[] = {{{"a.book rows", 11}, {76, true}}, {{"b.book rows", 11}, {2, true}}};
static const watchrules_figure unknown = {0};

static watchrules_figures ordinary_day(void) {
    return (watchrules_figures){.sums_known = true, .full_days = watchrules_known(7), .slow_of_last = watchrules_known(2),
                                .slow_ago_s = watchrules_known(7200), .slow_six_hours = watchrules_known(1),
                                .requests_six_hours = watchrules_known(200), .long_turns_hour = watchrules_known(0),
                                .long_turns_six_hours = watchrules_known(0), .outside_ms_hour = watchrules_known(65000),
                                .outside_ms_most_of_four = watchrules_known(65000), .requests_hour = watchrules_known(40),
                                .failed_hour = watchrules_known(1), .failed_four_hours = watchrules_known(0),
                                .grown_today = watchrules_known(56000000), .grown_yesterday = watchrules_known(50000000),
                                .grown_usual = watchrules_known(50000000), .offline_ms = watchrules_known(3000), .tables = ordinary_tables, .table_count = 2};
}

static watchbook_state book;
static watchrules_figures day;
static watchrules_figures between;
static watchrules_figures well;
static notify_watch last;

__attribute__((noinline)) static void start(void) {
    memset(&book, 0, sizeof book);
    day = ordinary_day();
    between = day;
    well = day;
}

__attribute__((noinline)) static uint32_t told(watchrules_figures seen, int64_t hours) {
    static watchrules_figures figures;
    watchrules_change change;
    uint32_t count = 0;
    figures = seen;
    figures.now_us = MORNING_US + hours * HOUR_US;
    while (watchrules_next(&book, &figures, &change)) {
        const uint16_t kind = watchrules_event(&change, program, &last);
        watchbook_kit_fold(&book, &(ev_head){.kind = kind, .time_us = figures.now_us}, &last, change.subject);
        if (++count > CALLS_MOST) return count;
    }
    return count;
}

static void check_figure(ctest_t *test, int64_t value, int64_t limit) {
    CHECK_EQ_I64(test, last.value, value);
    CHECK_EQ_I64(test, last.limit, limit);
}

static void check_begins_once(ctest_t *test, uint8_t rule) {
    const watchbook_row *row;
    CHECK_EQ_U64(test, told(day, 0), 1);
    CHECK_EQ_U64(test, told(day, 1), 0);
    row = watchbook_open_at(&book, 0);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->rule, rule);
    CHECK_EQ_I64(test, row->value, last.value);
    CHECK_EQ_U64(test, row->program[0], 0xab);
    CHECK_EQ_U64(test, book.unapplied, 0);
}

__attribute__((noinline)) static void check_nothing_known_decides_nothing(ctest_t *test) {
    static watchrules_figures nothing;
    const uint32_t open = book.open_count;
    nothing = (watchrules_figures){.sums_known = true, .tables = day.tables, .table_count = day.table_count};
    CHECK_EQ_U64(test, told(nothing, 100), 0);
    CHECK_EQ_U64(test, book.open_count, open);
}

static void check_stays_then_ends(ctest_t *test) {
    CHECK_EQ_U64(test, told(between, 7), 0);
    CHECK_EQ_U64(test, book.open_count, 1);
    CHECK_EQ_U64(test, told(well, 5), 0);
    CHECK_EQ_U64(test, told(well, 6), 1);
    CHECK_EQ_U64(test, book.open_count, 0);
    CHECK_EQ_U64(test, book.past_count, 1);
    CHECK_EQ_U64(test, told(well, 9), 0);
}

static void t_an_ordinary_day_tells_nothing(ctest_t *test) {
    start();
    CHECK_EQ_U64(test, told(day, 0), 0);
    day.offline_ms = watchrules_known(14000);
    day.outside_ms_hour = watchrules_known(88000);
    day.grown_today = watchrules_known(79000000);
    CHECK_EQ_U64(test, told(day, 1), 0);
}

static void t_an_alarm_without_figures_neither_begins_nor_ends(ctest_t *test) {
    start();
    day.slow_of_last = watchrules_known(3);
    day.long_turns_hour = watchrules_known(3);
    day.outside_ms_hour = watchrules_known(180001);
    day.offline_ms = watchrules_known(15001);
    day.grown_today = watchrules_known(80000001);
    day.failed_hour = watchrules_known(5);
    check_nothing_known_decides_nothing(test);
    CHECK_EQ_U64(test, told(day, 0), NOTIFY_WATCH_RULE_LAST - 1);
    check_nothing_known_decides_nothing(test);
    CHECK_EQ_U64(test, told(well, 101), NOTIFY_WATCH_RULE_LAST - 1);
}

static void t_a_figure_below_nought_is_not_known(ctest_t *test) {
    start();
    day.slow_of_last = watchrules_known(3);
    day.slow_ago_s = (watchrules_figure){.value = -7, .known = true};
    CHECK(test, !watchrules_known(-1).known);
    CHECK_EQ_U64(test, told(day, 0), 0);
}

static void t_slow(ctest_t *test) {
    start();
    day.slow_of_last = watchrules_known(3);
    between.slow_six_hours = watchrules_known(4);
    well.slow_six_hours = watchrules_known(3);
    day.full_days = watchrules_known(1);
    CHECK_EQ_U64(test, told(day, 0), 0);
    day.full_days = watchrules_known(2);
    day.slow_ago_s = watchrules_known(WATCHRULES_SLOW_LATELY_S);
    CHECK_EQ_U64(test, told(day, 0), 0);
    day.slow_ago_s = watchrules_known(WATCHRULES_SLOW_LATELY_S - 1);
    check_begins_once(test, NOTIFY_WATCH_SLOW);
    check_figure(test, 3, 3);
    check_stays_then_ends(test);
    check_figure(test, 3, 4);
}

static void t_slow_ends_in_a_quiet_night(ctest_t *test) {
    start();
    day.slow_of_last = watchrules_known(3);
    CHECK_EQ_U64(test, told(day, 0), 1);
    well.requests_six_hours = watchrules_known(0);
    well.slow_six_hours = watchrules_known(1);
    CHECK_EQ_U64(test, told(well, 8), 0);
    well.slow_six_hours = watchrules_known(0);
    CHECK_EQ_U64(test, told(well, 8), 1);
    check_figure(test, 0, 1);
}

static void t_turn(ctest_t *test) {
    start();
    day.long_turns_hour = watchrules_known(3);
    day.long_turns_six_hours = watchrules_known(3);
    between.long_turns_six_hours = watchrules_known(1);
    check_begins_once(test, NOTIFY_WATCH_TURN);
    check_figure(test, 3, 3);
    check_stays_then_ends(test);
    check_figure(test, 0, 1);
}

static void t_outside(ctest_t *test) {
    start();
    day.outside_ms_hour = watchrules_known(180001);
    day.outside_ms_most_of_four = watchrules_known(180001);
    between.outside_ms_most_of_four = watchrules_known(120000);
    well.outside_ms_hour = watchrules_known(100);
    well.outside_ms_most_of_four = watchrules_known(119999);
    check_begins_once(test, NOTIFY_WATCH_OUTSIDE);
    check_figure(test, 180001, 180000);
    check_stays_then_ends(test);
    check_figure(test, 119999, 120000);
}

static void t_offline(ctest_t *test) {
    start();
    day.offline_ms = watchrules_known(15001);
    between.offline_ms = unknown;
    well.offline_ms = watchrules_known(9999);
    check_begins_once(test, NOTIFY_WATCH_OFFLINE);
    check_figure(test, 15001, 15000);
    check_stays_then_ends(test);
    check_figure(test, 9999, 10000);
}

static void t_growth(ctest_t *test) {
    start();
    day.grown_today = watchrules_known(80000001);
    between.grown_today = watchrules_known(1000);
    between.grown_yesterday = watchrules_known(90000000);
    well.grown_today = watchrules_known(79000000);
    check_begins_once(test, NOTIFY_WATCH_GROWTH);
    check_figure(test, 80000001, 80000000);
    check_stays_then_ends(test);
    check_figure(test, 50000000, 65000000);
}

static void grows(int64_t today, int64_t yesterday, int64_t usual) {
    day.grown_today = watchrules_known(today * MEGA);
    day.grown_yesterday = watchrules_known(yesterday * MEGA);
    day.grown_usual = watchrules_known(usual * MEGA);
}

static uint32_t told_grown(int64_t today, int64_t yesterday, int64_t usual, int64_t hours) {
    grows(today, yesterday, usual);
    return told(day, hours);
}

static void t_growth_of_a_week_is_the_usual_one(ctest_t *test) {
    start();
    CHECK_EQ_U64(test, told_grown(81, 70, 70, 0), 1);
    CHECK_EQ_U64(test, told(day, 7 * HOURS_OF_DAY - 1), 0);
    CHECK_EQ_U64(test, told(day, 7 * HOURS_OF_DAY), 1);
    check_figure(test, 70 * MEGA, 112 * MEGA);
    CHECK_EQ_U64(test, book.open_count, 0);
    day.grown_today = watchrules_known(112 * MEGA + 1);
    CHECK_EQ_U64(test, told(day, 200), 1);
    check_figure(test, 112 * MEGA + 1, 112 * MEGA);
    CHECK_EQ_U64(test, told_grown(20, 70, 70, 206), 1);
    check_figure(test, 70 * MEGA, 91 * MEGA);
    CHECK_EQ_U64(test, told_grown(111, 70, 70, 300), 0);
}

static void t_large_and_small_days_in_turn_are_one_alarm(ctest_t *test) {
    start();
    for (int64_t passed = 0; passed < 7; passed++) {
        const bool large = passed % 2 == 0;
        CHECK_EQ_U64(test, told_grown(large ? 90 : 40, large ? 40 : 90, 70, passed * HOURS_OF_DAY), passed == 0 ? 1U : 0U);
    }
    CHECK_EQ_U64(test, book.open_count, 1);
}

static void t_one_large_day_does_not_become_the_usual_one(ctest_t *test) {
    start();
    CHECK_EQ_U64(test, told_grown(81, 50, 50, 0), 1);
    CHECK_EQ_U64(test, told_grown(600, 70, 70, 7 * HOURS_OF_DAY), 2);
    CHECK_EQ_U64(test, book.open_count, 1);
    check_figure(test, 600 * MEGA, 112 * MEGA);
    CHECK_EQ_U64(test, told_grown(600, 600, 70, 8 * HOURS_OF_DAY), 0);
    CHECK_EQ_U64(test, book.open_count, 1);
}

static void t_the_limit_of_growth_comes_down_again(ctest_t *test) {
    start();
    CHECK_EQ_U64(test, told_grown(200, 200, 50, 0), 1);
    CHECK_EQ_U64(test, told_grown(200, 200, 200, 9 * HOURS_OF_DAY), 1);
    check_figure(test, 200 * MEGA, 320 * MEGA);
    CHECK_EQ_U64(test, told_grown(300, 200, 200, 10 * HOURS_OF_DAY), 0);
    CHECK_EQ_U64(test, told_grown(300, 50, 50, 100 * HOURS_OF_DAY), 1);
    check_figure(test, 300 * MEGA, 80 * MEGA);
}

static void t_a_week_nobody_saw_is_not_the_usual_one(ctest_t *test) {
    start();
    CHECK_EQ_U64(test, told_grown(81, 50, 50, 0), 1);
    grows(75, 75, 0);
    day.grown_usual = (watchrules_figure){.value = 75 * MEGA, .known = false};
    CHECK_EQ_U64(test, told(day, 9 * HOURS_OF_DAY), 0);
    CHECK_EQ_U64(test, book.open_count, 1);
    CHECK_EQ_U64(test, told_grown(75, 75, 50, 9 * HOURS_OF_DAY), 0);
    grows(75, 75, 75);
    day.grown_today = (watchrules_figure){.value = 75 * MEGA, .known = false};
    CHECK_EQ_U64(test, told(day, 9 * HOURS_OF_DAY), 0);
    CHECK_EQ_U64(test, told_grown(75, 75, 75, 9 * HOURS_OF_DAY), 1);
}

static void t_failed(ctest_t *test) {
    start();
    day.failed_hour = watchrules_known(5);
    day.requests_hour = watchrules_known(500);
    CHECK_EQ_U64(test, told(day, 0), 0);
    day.requests_hour = watchrules_known(499);
    day.full_days = watchrules_known(1);
    CHECK_EQ_U64(test, told(day, 0), 0);
    day.full_days = watchrules_known(2);
    between.failed_four_hours = watchrules_known(1);
    check_begins_once(test, NOTIFY_WATCH_FAILED);
    check_figure(test, 5, 5);
    check_stays_then_ends(test);
    check_figure(test, 0, 1);
}

static void t_room(ctest_t *test) {
    static const watchrules_table full[] = {{{"a.book rows", 11}, {80, true}}, {{"b.book rows", 11}, {79, true}}};
    static const watchrules_table less[] = {{{"a.book rows", 11}, {75, true}}, {{"b.book rows", 11}, {79, true}}};
    static const watchrules_table one_unknown[] = {{{"a.book rows", 11}, {0, false}}, {{"b.book rows", 11}, {79, true}}};
    static const watchrules_table good[] = {{{"a.book rows", 11}, {74, true}}, {{"b.book rows", 11}, {79, true}}};
    start();
    day.tables = full;
    between.tables = less;
    well.tables = good;
    check_begins_once(test, NOTIFY_WATCH_ROOM);
    CHECK(test, core_str_eq(watchbook_subject(&book.open[0]), core_str_from_cstr("a.book rows")));
    day.table_count = 0;
    CHECK_EQ_U64(test, told(day, 7), 0);
    day.table_count = 2;
    day.tables = one_unknown;
    CHECK_EQ_U64(test, told(day, 7), 0);
    check_stays_then_ends(test);
    check_figure(test, 74, 75);
}

static void t_a_table_that_is_gone_ends_its_alarm(ctest_t *test) {
    static const watchrules_table full[] = {{{"old.book rows", 13}, {90, true}}};
    start();
    day.tables = full;
    day.table_count = 1;
    CHECK_EQ_U64(test, told(day, 0), 1);
    CHECK_EQ_U64(test, told(between, 5), 0);
    CHECK_EQ_U64(test, told(between, 6), 1);
    CHECK_EQ_U64(test, book.open_count, 0);
}

static void t_nothing_is_judged_before_the_sums_are_there(ctest_t *test) {
    start();
    day.offline_ms = watchrules_known(90000);
    day.sums_known = false;
    CHECK_EQ_U64(test, told(day, 0), 0);
    day.sums_known = true;
    CHECK_EQ_U64(test, told(day, 0), 1);
    well.sums_known = false;
    CHECK_EQ_U64(test, told(well, 9), 0);
}

static void t_a_clock_set_back_does_not_hold_an_alarm(ctest_t *test) {
    start();
    day.offline_ms = watchrules_known(90000);
    CHECK_EQ_U64(test, told(day, 48), 1);
    CHECK_EQ_U64(test, told(well, 44), 0);
    CHECK_EQ_U64(test, told(well, 24), 1);
}

static watchrules_table many[WORST_TABLES];
static char many_names[WORST_TABLES][NAME_BYTES];

static void full_tables(int64_t percent) {
    for (uint32_t index = 0; index < WORST_TABLES; index++) {
        snprintf(many_names[index], sizeof many_names[index], "table %u", index);
        many[index] = (watchrules_table){.name = core_str_from_cstr(many_names[index]), .percent = watchrules_known(percent)};
    }
}

static void every_rule_begins(watchrules_figures *figures) {
    figures->slow_of_last = watchrules_known(3);
    figures->long_turns_hour = watchrules_known(3);
    figures->outside_ms_hour = watchrules_known(180001);
    figures->offline_ms = watchrules_known(15001);
    figures->grown_today = watchrules_known(300000000);
    figures->failed_hour = watchrules_known(5);
}

typedef struct missing_figure {
    size_t place;
    uint8_t rule;
} missing_figure;

static void take_away(watchrules_figures *figures, size_t place) {
    memcpy((unsigned char *)figures + place + offsetof(watchrules_figure, known), &(bool){false}, sizeof(bool));
}

static bool is_open(uint8_t rule) {
    return watchbook_find(&book, rule, (core_str_t){NULL, 0}) != NULL;
}

static void t_with_one_figure_missing_its_alarm_does_not_begin(ctest_t *test) {
    static const missing_figure cases[] = {
        {offsetof(watchrules_figures, slow_of_last), NOTIFY_WATCH_SLOW},     {offsetof(watchrules_figures, full_days), NOTIFY_WATCH_SLOW},
        {offsetof(watchrules_figures, slow_ago_s), NOTIFY_WATCH_SLOW},       {offsetof(watchrules_figures, long_turns_hour), NOTIFY_WATCH_TURN},
        {offsetof(watchrules_figures, outside_ms_hour), NOTIFY_WATCH_OUTSIDE}, {offsetof(watchrules_figures, offline_ms), NOTIFY_WATCH_OFFLINE},
        {offsetof(watchrules_figures, grown_today), NOTIFY_WATCH_GROWTH},    {offsetof(watchrules_figures, failed_hour), NOTIFY_WATCH_FAILED},
        {offsetof(watchrules_figures, requests_hour), NOTIFY_WATCH_FAILED},  {offsetof(watchrules_figures, full_days), NOTIFY_WATCH_FAILED}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        start();
        every_rule_begins(&day);
        take_away(&day, cases[index].place);
        CHECK(test, told(day, 0) > 0);
        CHECK(test, !is_open(cases[index].rule));
    }
}

static void t_with_one_figure_missing_its_alarm_does_not_end(ctest_t *test) {
    static const missing_figure cases[] = {
        {offsetof(watchrules_figures, slow_six_hours), NOTIFY_WATCH_SLOW},       {offsetof(watchrules_figures, requests_six_hours), NOTIFY_WATCH_SLOW},
        {offsetof(watchrules_figures, slow_of_last), NOTIFY_WATCH_SLOW},         {offsetof(watchrules_figures, long_turns_six_hours), NOTIFY_WATCH_TURN},
        {offsetof(watchrules_figures, outside_ms_most_of_four), NOTIFY_WATCH_OUTSIDE}, {offsetof(watchrules_figures, offline_ms), NOTIFY_WATCH_OFFLINE},
        {offsetof(watchrules_figures, grown_yesterday), NOTIFY_WATCH_GROWTH},    {offsetof(watchrules_figures, grown_today), NOTIFY_WATCH_GROWTH},
        {offsetof(watchrules_figures, grown_usual), NOTIFY_WATCH_GROWTH},        {offsetof(watchrules_figures, failed_four_hours), NOTIFY_WATCH_FAILED}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        start();
        every_rule_begins(&day);
        CHECK_EQ_U64(test, told(day, 0), NOTIFY_WATCH_RULE_LAST - 1);
        take_away(&well, cases[index].place);
        CHECK(test, told(well, 7) > 0);
        CHECK(test, is_open(cases[index].rule));
        CHECK_EQ_U64(test, book.open_count, 1);
    }
}

static void t_an_alarm_that_would_begin_again_does_not_end(ctest_t *test) {
    start();
    every_rule_begins(&day);
    CHECK_EQ_U64(test, told(day, 0), NOTIFY_WATCH_RULE_LAST - 1);
    day.offline_ms = well.offline_ms;
    CHECK_EQ_U64(test, told(day, 7), 1);
    CHECK_EQ_U64(test, book.open_count, NOTIFY_WATCH_RULE_LAST - 2);
    CHECK_EQ_U64(test, told(well, 8), NOTIFY_WATCH_RULE_LAST - 2);
}

static void t_full_tables_leave_every_rule_its_place(ctest_t *test) {
    start();
    full_tables(99);
    day.tables = many;
    day.table_count = WORST_TABLES;
    CHECK_EQ_U64(test, told(day, 0), WATCHRULES_ROOM_OPEN);
    every_rule_begins(&day);
    CHECK_EQ_U64(test, told(day, 1), NOTIFY_WATCH_RULE_LAST - 1);
    CHECK_EQ_U64(test, book.open_count, WATCHBOOK_OPEN);
    CHECK_EQ_U64(test, book.unapplied, 0);
}

typedef struct event_seen {
    int64_t moment_us;
    uint32_t source;
    bool over;
} event_seen;

static event_seen events[EVENTS_MOST];
static uint32_t event_count;

static uint32_t source_of(const watchrules_change *change) {
    uint32_t number = 0;
    if (change->rule != NOTIFY_WATCH_ROOM) return WORST_TABLES + change->rule;
    while (number < WORST_TABLES && !core_str_eq(many[number].name, change->subject)) number++;
    return number;
}

__attribute__((noinline)) static void worst_minute(int64_t minute) {
    static watchrules_figures figures;
    watchrules_change change;
    figures = ordinary_day();
    if (minute % 2 == 0) every_rule_begins(&figures);
    full_tables(minute % 2 == 0 ? 80 : 74);
    figures.tables = many;
    figures.table_count = WORST_TABLES;
    figures.now_us = MORNING_US + minute * MINUTE_US;
    while (event_count < EVENTS_MOST && watchrules_next(&book, &figures, &change)) {
        const uint16_t kind = watchrules_event(&change, program, &last);
        events[event_count++] = (event_seen){.moment_us = figures.now_us, .source = source_of(&change), .over = change.over};
        watchbook_kit_fold(&book, &(ev_head){.kind = kind, .time_us = figures.now_us}, &last, change.subject);
    }
}

static uint32_t within_a_day(uint32_t first, bool all) {
    const int64_t end_us = events[first].moment_us + HOURS_OF_DAY * HOUR_US;
    uint32_t count = 0;
    for (uint32_t place = first; place < event_count && events[place].moment_us < end_us; place++) {
        count += all || (!events[place].over && events[place].source == events[first].source) ? 1u : 0u;
    }
    return count;
}

static void t_the_worst_figures_write_little(ctest_t *test) {
    uint32_t most = 0;
    start();
    event_count = 0;
    for (int64_t minute = 0; minute < WORST_DAYS * MINUTES_OF_DAY; minute++) worst_minute(minute);
    CHECK(test, event_count > WATCHBOOK_OPEN * 2 && event_count < EVENTS_MOST);
    for (uint32_t first = 0; first < event_count; first++) {
        const uint32_t whole = within_a_day(first, true);
        CHECK(test, events[first].over || within_a_day(first, false) <= 4u);
        most = whole > most ? whole : most;
    }
    CHECK(test, most <= WATCHRULES_EVENTS_A_DAY);
    CHECK_EQ_U64(test, WATCHRULES_EVENTS_A_DAY, 256);
    CHECK_EQ_U64(test, book.unapplied, 0);
}

CTEST_SUITE("watchrules", {"an_ordinary_day_tells_nothing", t_an_ordinary_day_tells_nothing},
            {"an_alarm_without_figures_neither_begins_nor_ends", t_an_alarm_without_figures_neither_begins_nor_ends},
            {"a_figure_below_nought_is_not_known", t_a_figure_below_nought_is_not_known}, {"slow", t_slow},
            {"slow_ends_in_a_quiet_night", t_slow_ends_in_a_quiet_night}, {"turn", t_turn}, {"outside", t_outside},
            {"offline", t_offline}, {"growth", t_growth}, {"growth_of_a_week_is_the_usual_one", t_growth_of_a_week_is_the_usual_one},
            {"large_and_small_days_in_turn_are_one_alarm", t_large_and_small_days_in_turn_are_one_alarm},
            {"one_large_day_does_not_become_the_usual_one", t_one_large_day_does_not_become_the_usual_one},
            {"the_limit_of_growth_comes_down_again", t_the_limit_of_growth_comes_down_again},
            {"a_week_nobody_saw_is_not_the_usual_one", t_a_week_nobody_saw_is_not_the_usual_one},
            {"failed", t_failed}, {"room", t_room}, {"a_table_that_is_gone_ends_its_alarm", t_a_table_that_is_gone_ends_its_alarm},
            {"nothing_is_judged_before_the_sums_are_there", t_nothing_is_judged_before_the_sums_are_there},
            {"a_clock_set_back_does_not_hold_an_alarm", t_a_clock_set_back_does_not_hold_an_alarm},
            {"with_one_figure_missing_its_alarm_does_not_begin", t_with_one_figure_missing_its_alarm_does_not_begin},
            {"with_one_figure_missing_its_alarm_does_not_end", t_with_one_figure_missing_its_alarm_does_not_end},
            {"an_alarm_that_would_begin_again_does_not_end", t_an_alarm_that_would_begin_again_does_not_end},
            {"full_tables_leave_every_rule_its_place", t_full_tables_leave_every_rule_its_place},
            {"the_worst_figures_write_little", t_the_worst_figures_write_little})
