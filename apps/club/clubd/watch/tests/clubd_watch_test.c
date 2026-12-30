#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/tests/kit.h"
#include "apps/club/clubd/watch/clubd_watch.h"
#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/times_kit.h"
#include "systems/front/shared/watchbook/tests/watchbook_kit.h"
#include "tools/fill/fill_tables.h"

enum { TODAY = 20800, HOUR_NOW = TODAY * 24 + 12, PIECES_MOST = 1000, LARGEST_TABLE = 4194304,
       SLOW_LOOK_US = 40000, WRITES_EVERY_TURN_US = 4000000, WATCH_MS = 130000, WRITES_LEAST = 20,
       MONTH_DAYS = 30, DAY_HOURS = 24, CHANGES_MOST = 100 };

static const int64_t SECOND_US = 1000000;
static const int64_t HOUR_US = 3600000000;
static const int64_t NOW_US = HOUR_NOW * INT64_C(3600000000) + 1000000;

static timesums sums;

static timesums_day *day_at(int64_t day) {
    timesums_day *held = &sums.days[(uint64_t)day % TIMESUMS_DAYS];
    held->day = day;
    return held;
}

static timesums_hour *hour_at(int64_t hour) {
    timesums_hour *held = &sums.hours[(uint64_t)hour % TIMESUMS_HOURS];
    held->hour = hour;
    return held;
}

static watchrules_figures figures;

static clubd_watch_rooms counted;

static void take_figures(bool known, int64_t now_us) {
    clubd_watch_figures(&(clubd_watch_seen){.sums = &sums, .rooms = &counted, .now_us = now_us, .sums_known = known}, &figures);
}

static void check_known(ctest_t *test, watchrules_figure figure, int64_t value) {
    CHECK(test, figure.known);
    CHECK_EQ_I64(test, figure.value, value);
}

static void t_an_empty_book_of_sums_knows_nothing(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    take_figures(false, NOW_US);
    CHECK(test, !figures.sums_known && !figures.requests_hour.known);
    take_figures(true, NOW_US);
    CHECK(test, figures.sums_known && !figures.slow_ago_s.known && !figures.offline_ms.known);
    CHECK(test, !figures.grown_today.known && !figures.grown_yesterday.known);
    check_known(test, figures.full_days, 0);
    check_known(test, figures.requests_hour, 0);
}

static void fill_hours(void) {
    *hour_at(HOUR_NOW) = (timesums_hour){.hour = HOUR_NOW, .outside_us = 5000, .requests = 40, .failed = 1, .long_turns = 2, .slow = 1};
    *hour_at(HOUR_NOW - 3) = (timesums_hour){.hour = HOUR_NOW - 3, .outside_us = 9000, .requests = 7, .failed = 10, .long_turns = 20};
    *hour_at(HOUR_NOW - 5) = (timesums_hour){.hour = HOUR_NOW - 5, .outside_us = 70000, .failed = 100, .long_turns = 200, .slow = 3};
    *hour_at(HOUR_NOW - 6) = (timesums_hour){.hour = HOUR_NOW - 6, .outside_us = 90000, .requests = 9, .long_turns = 2000, .slow = 9};
}

static void t_the_hours_are_taken_apart(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    fill_hours();
    take_figures(true, NOW_US);
    check_known(test, figures.long_turns_hour, 2);
    check_known(test, figures.long_turns_six_hours, 222);
    check_known(test, figures.outside_ms_hour, 5);
    check_known(test, figures.outside_ms_most_of_four, 9);
    check_known(test, figures.requests_hour, 40);
    check_known(test, figures.requests_six_hours, 47);
    check_known(test, figures.slow_six_hours, 4);
    check_known(test, figures.failed_hour, 1);
    check_known(test, figures.failed_four_hours, 11);
}

static void fill_days(void) {
    memset(&sums, 0, sizeof sums);
    day_at(TODAY - 2)->log_bytes = 1000;
    day_at(TODAY - 1)->log_bytes = 1300;
    day_at(TODAY)->log_bytes = 1350;
    sums.slow = 5;
    sums.slow_seen_us = NOW_US - 7 * SECOND_US;
    sums.life.known = true;
    sums.life.offline_us = 27000000;
}

static void t_the_days_tell_how_the_file_grew(ctest_t *test) {
    fill_days();
    take_figures(true, NOW_US);
    check_known(test, figures.full_days, 1);
    check_known(test, figures.grown_yesterday, 300);
    check_known(test, figures.grown_today, 50);
    check_known(test, figures.slow_of_last, 2);
    check_known(test, figures.slow_ago_s, 7);
    check_known(test, figures.offline_ms, 27000);
    day_at(TODAY - 1)->log_bytes = 1400;
    sums.life.known = false;
    take_figures(true, NOW_US);
    CHECK(test, !figures.grown_today.known && !figures.offline_ms.known);
}

static void t_a_long_start_is_told_for_a_day(ctest_t *test) {
    static const int64_t DAY_US = 86400000000;
    const int64_t began_us = NOW_US - DAY_US;
    timelife life = {.kind = TIMELIFE_STOP, .began_us = began_us - 20 * SECOND_US};
    memset(&sums, 0, sizeof sums);
    timesums_live(&sums, &life);
    life = (timelife){.kind = TIMELIFE_START, .began_us = began_us};
    timesums_live(&sums, &life);
    take_figures(true, NOW_US - 1);
    check_known(test, figures.offline_ms, 20000);
    take_figures(true, NOW_US);
    check_known(test, figures.offline_ms, 0);
    life = (timelife){.kind = TIMELIFE_SWITCH, .began_us = began_us + SECOND_US};
    timesums_live(&sums, &life);
    take_figures(true, began_us + 2 * SECOND_US);
    check_known(test, figures.offline_ms, 0);
}

static void t_the_usual_growth_is_the_middle_of_six_known_days(ctest_t *test) {
    static const uint64_t sizes[TIMESUMS_DAYS] = {1000, 1600, 1610, 1680, 1750, 1820, 1890, 9999};
    memset(&sums, 0, sizeof sums);
    for (int64_t back = 0; back < TIMESUMS_DAYS; back++) day_at(TODAY - back)->log_bytes = sizes[TIMESUMS_DAYS - 1 - back];
    take_figures(true, NOW_US);
    check_known(test, figures.grown_usual, 70);
    day_at(TODAY - 3)->log_bytes = 0;
    take_figures(true, NOW_US);
    CHECK(test, !figures.grown_usual.known && figures.grown_yesterday.known);
}

static watchbook_state month;

__attribute__((noinline)) static uint32_t begun_now(int64_t now_us, uint8_t rule) {
    static const uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES] = {1};
    watchrules_change change;
    notify_watch event;
    uint32_t begun = 0;
    take_figures(true, now_us);
    for (uint32_t turn = 0; turn < CHANGES_MOST && watchrules_next(&month, &figures, &change); turn++) {
        const uint16_t kind = watchrules_event(&change, program, &event);
        watchbook_kit_fold(&month, &(ev_head){.kind = kind, .time_us = now_us}, &event, change.subject);
        begun += change.rule == rule && !change.over ? 1u : 0u;
    }
    return begun;
}

static uint32_t alarms_of_a_month(const uint64_t megabytes[2], int64_t between_h) {
    static const uint64_t MEGA = 1000000;
    uint64_t bytes = 1000 * MEGA;
    uint32_t begun = 0;
    memset(&sums, 0, sizeof sums);
    memset(&month, 0, sizeof month);
    for (int64_t hour = 0; hour < (MONTH_DAYS + TIMESUMS_DAYS) * DAY_HOURS; hour++) {
        const int64_t day = hour / DAY_HOURS;
        const int64_t now_us = (TODAY * INT64_C(24) + hour) * HOUR_US + 1;
        const timelife size = {.kind = TIMELIFE_SIZE, .began_us = now_us, .log_bytes = bytes};
        if (hour % between_h == 0) timesums_live(&sums, &size);
        begun += begun_now(now_us + SECOND_US, NOTIFY_WATCH_GROWTH);
        bytes += (day < TIMESUMS_DAYS ? 50 : megabytes[day % 2]) * MEGA / DAY_HOURS;
    }
    return begun;
}

static void t_a_month_that_goes_up_and_down_is_few_alarms(ctest_t *test) {
    CHECK_EQ_U64(test, alarms_of_a_month((const uint64_t[2]){52, 52}, 1), 0);
    CHECK_EQ_U64(test, alarms_of_a_month((const uint64_t[2]){52, 52}, 37), 0);
    CHECK_EQ_U64(test, alarms_of_a_month((const uint64_t[2]){200, 200}, 1), 1);
    CHECK_EQ_U64(test, alarms_of_a_month((const uint64_t[2]){90, 40}, 1), 3);
}

static void looked(int64_t began_us, timerow_end ended, uint32_t whole_us, uint32_t longest_us) {
    timerow row = {.kind = TIMEROW_PAGE, .ended = ended & UINT8_MAX, .status = 200, .began_us = began_us, .whole_us = whole_us, .longest_us = longest_us};
    timerow_name(&row, core_str_from_cstr("tonight"));
    timesums_add(&sums, &row);
}

static uint32_t failed_alarms_after(uint32_t looks, uint32_t whole_us, uint32_t longest_us) {
    memset(&sums, 0, sizeof sums);
    memset(&month, 0, sizeof month);
    for (int64_t back = TIMESUMS_DAYS - 1; back >= 0; back--) looked(NOW_US - back * DAY_HOURS * HOUR_US, TIMEROW_WHOLE, 900, 0);
    for (uint32_t look = 0; look < looks; look++) looked(NOW_US + look, look % 2 == 0 ? TIMEROW_CUT : TIMEROW_UNANSWERED, whole_us, longest_us);
    return begun_now(NOW_US + 60 * SECOND_US, NOTIFY_WATCH_FAILED);
}

static void t_one_long_stall_rings_and_people_who_tap_on_do_not(ctest_t *test) {
    CHECK_EQ_U64(test, failed_alarms_after(6, 900, 30000000), 1);
    CHECK_EQ_U64(test, failed_alarms_after(6, 20000000, 0), 1);
    CHECK_EQ_U64(test, failed_alarms_after(6, 2000000, 0), 0);
    CHECK_EQ_U64(test, failed_alarms_after(40, 2000000, 100000), 0);
    CHECK_EQ_U64(test, failed_alarms_after(4, 900, 30000000), 0);
}

static uint32_t outside_alarms_of(const uint8_t *seconds, uint32_t hours) {
    uint32_t begun = 0;
    memset(&sums, 0, sizeof sums);
    for (uint32_t hour = 0; hour < hours; hour++) {
        const int64_t now_us = NOW_US + hour * HOUR_US;
        const timerow row = {.kind = TIMEROW_TURN, .ended = TIMEROW_WHOLE, .calls = 1, .began_us = now_us, .outside_us = seconds[hour] * 1000000u};
        timesums_add(&sums, &row);
        begun += begun_now(now_us + SECOND_US, NOTIFY_WATCH_OUTSIDE);
    }
    return begun;
}

static void t_ordinary_waits_ring_nothing_and_end_an_alarm_of_the_lower_limit(ctest_t *test) {
    static const uint8_t ordinary[] = {75, 55, 88, 63, 56, 74, 63, 80, 77, 54, 63, 78};
    static const uint8_t stuck[] = {75, 181, 200, 121, 90, 80, 70, 88};
    static const uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES] = {1};
    const watchrules_change began = {.rule = NOTIFY_WATCH_OUTSIDE, .value = 60500, .limit = 60000};
    notify_watch event;
    const uint16_t kind = watchrules_event(&began, program, &event);
    memset(&month, 0, sizeof month);
    watchbook_kit_fold(&month, &(ev_head){.kind = kind, .time_us = NOW_US - 1}, &event, began.subject);
    CHECK_EQ_U64(test, month.open_count, 1);
    CHECK_EQ_U64(test, outside_alarms_of(ordinary, sizeof ordinary), 0);
    CHECK(test, month.open_count == 0 && month.past_count == 1 && month.unapplied == 0);
    CHECK_EQ_U64(test, outside_alarms_of(stuck, sizeof stuck), 1);
}

static void t_a_clock_behind_the_sums_knows_nothing(ctest_t *test) {
    fill_days();
    sums.life.seen_us = NOW_US;
    take_figures(true, NOW_US - 60 * SECOND_US);
    CHECK(test, figures.sums_known);
    take_figures(true, NOW_US - 61 * SECOND_US);
    CHECK(test, !figures.sums_known && !figures.slow_of_last.known);
}

static uint32_t tables_listed(void) {
    uint32_t count = 0;
    while (fill_table_at(count) != NULL) count++;
    return count;
}

static void check_rooms(ctest_t *test, const clubd_watch_rooms *rooms) {
    for (uint32_t place = 0; place < rooms->count; place++) {
        const fill_table *table = fill_table_at(place);
        const core_str_t name = rooms->tables[place].name;
        if (table->kind == FILL_LOST) {
            CHECK_EQ_U64(test, name.len, 0);
            continue;
        }
        CHECK(test, name.len > 0 && rooms->places[place] == fill_places(table));
        check_known(test, rooms->tables[place].percent, fill_percent(table, rooms->used[place]));
        CHECK(test, table->kind != FILL_PLACES || table->room <= LARGEST_TABLE);
        for (uint32_t other = 0; other < place; other++) CHECK(test, !core_str_eq(name, rooms->tables[other].name));
    }
}

static void check_groups(ctest_t *test, const clubd_watch_rooms *rooms) {
    uint32_t menus = 0;
    CHECK(test, rooms->group_count > 0 && rooms->group_count < rooms->count);
    for (uint32_t place = 0; place < rooms->group_count; place++) {
        const core_str_t name = rooms->groups[place].name;
        CHECK(test, name.len > 0 && name.len <= NOTIFY_WATCH_SUBJECT_MAX && rooms->groups[place].percent.known);
        menus += core_str_eq(name, core_str_from_cstr("endpoints.table menu")) ? 1u : 0u;
        for (uint32_t other = 0; other < place; other++) CHECK(test, !core_str_eq(name, rooms->groups[other].name));
    }
    CHECK_EQ_U64(test, menus, 1);
}

static void t_every_table_is_counted_once_an_hour_in_pieces(ctest_t *test) {
    const clubd_watch_rooms *rooms = &counted;
    uint32_t turns = 0;
    memset(&counted, 0, sizeof counted);
    CHECK(test, clubd_kit_serving());
    while (rooms->counted_us == 0 && turns++ < PIECES_MOST) clubd_watch_piece(&counted, &clubd_kit_sim.memory.host, NOW_US);
    CHECK(test, turns > 1 && turns < PIECES_MOST);
    CHECK_EQ_U64(test, rooms->count, tables_listed());
    CHECK(test, rooms->count <= CLUBD_WATCH_TABLES);
    check_rooms(test, rooms);
    check_groups(test, rooms);
    clubd_watch_piece(&counted, &clubd_kit_sim.memory.host, NOW_US + HOUR_US - 1);
    CHECK_EQ_U64(test, rooms->next, 0);
    clubd_watch_piece(&counted, &clubd_kit_sim.memory.host, NOW_US + HOUR_US);
    CHECK(test, rooms->next > 0);
    CHECK(test, clubd_kit_stopped());
}

static const watchbook_state *book_now(void) {
    uint32_t bytes = 0;
    const watchbook_state *book = hostsim_state(&clubd_kit_sim, CLUB_FRONT, "notify.watch", &bytes);
    return bytes == sizeof *book ? book : NULL;
}

static bool served_slowly(int64_t micros_a_look) {
    if (!kit_ready(NULL) || !times_kit_ready(&clubd_kit_sim) || hostsim_serve_keys(&clubd_kit_sim) != 1) return false;
    if (hostsim_start(&clubd_kit_sim) != HOSTSIM_RUNNING || !clubd_kit_quiet()) return false;
    times_kit_micros_a_look = micros_a_look;
    return hostsim_run_for(&clubd_kit_sim, WATCH_MS) == HOSTSIM_RUNNING;
}

static void check_the_alarm(ctest_t *test, const watchbook_state *book) {
    const watchbook_row *row = watchbook_find(book, NOTIFY_WATCH_TURN, (core_str_t){NULL, 0});
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, book->unapplied, 0);
    CHECK(test, row->value >= row->limit);
    CHECK_EQ_I64(test, row->limit, WATCHRULES_TURN_BEGINS);
    CHECK_EQ_U64(test, row->program[0], 0x01);
    CHECK_EQ_U64(test, row->program[5], 0xab);
}

static void t_a_slow_program_opens_an_alarm_once(ctest_t *test) {
    const watchbook_state *book;
    CHECK(test, served_slowly(SLOW_LOOK_US));
    check_the_alarm(test, book_now());
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WATCH_MS), HOSTSIM_RUNNING);
    book = book_now();
    CHECK(test, book != NULL);
    CHECK_EQ_U64(test, book == NULL ? 1 : book->past_count, 0);
    CHECK(test, clubd_kit_stopped() && times_kit_end());
}

static void t_a_program_that_writes_its_times_in_every_turn_rings(ctest_t *test) {
    CHECK(test, served_slowly(WRITES_EVERY_TURN_US));
    CHECK(test, clubd_kit_sim.memory.times.times.store.writes > WRITES_LEAST);
    check_the_alarm(test, book_now());
    CHECK(test, clubd_kit_stopped() && times_kit_end());
}

CTEST_SUITE("clubd_watch",
            {"an_empty_book_of_sums_knows_nothing", t_an_empty_book_of_sums_knows_nothing},
            {"the_hours_are_taken_apart", t_the_hours_are_taken_apart},
            {"a_long_start_is_told_for_a_day", t_a_long_start_is_told_for_a_day},
            {"the_usual_growth_is_the_middle_of_six_known_days", t_the_usual_growth_is_the_middle_of_six_known_days},
            {"the_days_tell_how_the_file_grew", t_the_days_tell_how_the_file_grew},
            {"a_month_that_goes_up_and_down_is_few_alarms", t_a_month_that_goes_up_and_down_is_few_alarms},
            {"one_long_stall_rings_and_people_who_tap_on_do_not", t_one_long_stall_rings_and_people_who_tap_on_do_not},
            {"ordinary_waits_ring_nothing_and_end_an_alarm_of_the_lower_limit", t_ordinary_waits_ring_nothing_and_end_an_alarm_of_the_lower_limit},
            {"a_clock_behind_the_sums_knows_nothing", t_a_clock_behind_the_sums_knows_nothing},
            {"every_table_is_counted_once_an_hour_in_pieces", t_every_table_is_counted_once_an_hour_in_pieces},
            {"a_slow_program_opens_an_alarm_once", t_a_slow_program_opens_an_alarm_once},
            {"a_program_that_writes_its_times_in_every_turn_rings", t_a_program_that_writes_its_times_in_every_turn_rings})
