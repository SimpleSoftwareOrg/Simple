#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/tests/kit.h"
#include "apps/club/clubd/watch/clubd_watch.h"
#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/times_kit.h"
#include "tools/fill/fill_tables.h"

enum { TODAY = 20800, HOUR_NOW = TODAY * 24 + 12, PIECES_MOST = 1000, LARGEST_TABLE = 4194304, SLOW_LOOK_US = 40000, WATCH_MS = 130000 };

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

static void t_an_empty_book_of_sums_knows_nothing(ctest_t *test) {
    watchrules_figures figures;
    memset(&sums, 0, sizeof sums);
    clubd_watch_figures(&sums, false, NOW_US, &figures);
    CHECK(test, !figures.sums_known);
    CHECK_EQ_U64(test, figures.full_days, 0);
    CHECK_EQ_I64(test, figures.slow_ago_s, WATCHRULES_NOT_KNOWN);
    CHECK_EQ_I64(test, figures.offline_ms, WATCHRULES_NOT_KNOWN);
    CHECK_EQ_I64(test, figures.grown_today, WATCHRULES_NOT_KNOWN);
    CHECK_EQ_I64(test, figures.grown_yesterday, WATCHRULES_NOT_KNOWN);
    CHECK_EQ_U64(test, figures.requests_hour, 0);
}

static void fill_hours(void) {
    *hour_at(HOUR_NOW) = (timesums_hour){.hour = HOUR_NOW, .outside_us = 5000, .requests = 40, .failed = 1, .long_turns = 2};
    *hour_at(HOUR_NOW - 3) = (timesums_hour){.hour = HOUR_NOW - 3, .outside_us = 9000, .failed = 10, .long_turns = 20};
    *hour_at(HOUR_NOW - 4) = (timesums_hour){.hour = HOUR_NOW - 4, .outside_us = 70000, .failed = 100, .long_turns = 200};
    *hour_at(HOUR_NOW - 6) = (timesums_hour){.hour = HOUR_NOW - 6, .outside_us = 90000, .failed = 1000, .long_turns = 2000};
}

static void t_the_hours_are_taken_apart(ctest_t *test) {
    watchrules_figures figures;
    memset(&sums, 0, sizeof sums);
    fill_hours();
    clubd_watch_figures(&sums, true, NOW_US, &figures);
    CHECK(test, figures.sums_known);
    CHECK_EQ_U64(test, figures.long_turns_hour, 2);
    CHECK_EQ_U64(test, figures.long_turns_six_hours, 222);
    CHECK_EQ_I64(test, figures.outside_ms_hour, 5);
    CHECK_EQ_I64(test, figures.outside_ms_most_of_four, 9);
    CHECK_EQ_U64(test, figures.requests_hour, 40);
    CHECK_EQ_U64(test, figures.failed_hour, 1);
    CHECK_EQ_U64(test, figures.failed_four_hours, 11);
}

static void t_the_days_tell_how_the_file_grew(ctest_t *test) {
    watchrules_figures figures;
    memset(&sums, 0, sizeof sums);
    day_at(TODAY - 2)->log_bytes = 1000;
    day_at(TODAY - 1)->log_bytes = 1300;
    day_at(TODAY)->log_bytes = 1350;
    sums.slow = 5;
    sums.slow_seen_us = NOW_US - 7 * SECOND_US;
    sums.life.known = true;
    sums.life.offline_us = 27000000;
    clubd_watch_figures(&sums, true, NOW_US, &figures);
    CHECK_EQ_U64(test, figures.full_days, 1);
    CHECK_EQ_I64(test, figures.grown_yesterday, 300);
    CHECK_EQ_I64(test, figures.grown_today, 50);
    CHECK_EQ_U64(test, figures.slow_of_last, 2);
    CHECK_EQ_I64(test, figures.slow_ago_s, 7);
    CHECK_EQ_I64(test, figures.offline_ms, 27000);
    day_at(TODAY - 1)->log_bytes = 1400;
    sums.slow_seen_us = NOW_US + SECOND_US;
    clubd_watch_figures(&sums, true, NOW_US, &figures);
    CHECK_EQ_I64(test, figures.grown_today, WATCHRULES_NOT_KNOWN);
    CHECK_EQ_I64(test, figures.slow_ago_s, 0);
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
        CHECK_EQ_U64(test, rooms->tables[place].percent, fill_percent(table, rooms->used[place]));
        CHECK(test, table->kind != FILL_PLACES || table->room <= LARGEST_TABLE);
        for (uint32_t other = 0; other < place; other++) CHECK(test, !core_str_eq(name, rooms->tables[other].name));
    }
}

static void t_every_table_is_counted_once_an_hour_in_pieces(ctest_t *test) {
    const clubd_watch_rooms *rooms = clubd_watch_rooms_of();
    uint32_t turns = 0;
    CHECK(test, clubd_kit_serving());
    while (rooms->counted_us == 0 && turns++ < PIECES_MOST) clubd_watch_piece(&clubd_kit_sim.memory.host, NOW_US);
    CHECK(test, turns > 1 && turns < PIECES_MOST);
    CHECK_EQ_U64(test, rooms->count, tables_listed());
    CHECK(test, rooms->count <= CLUBD_WATCH_TABLES);
    check_rooms(test, rooms);
    clubd_watch_piece(&clubd_kit_sim.memory.host, NOW_US + HOUR_US - 1);
    CHECK_EQ_U64(test, rooms->next, 0);
    clubd_watch_piece(&clubd_kit_sim.memory.host, NOW_US + HOUR_US);
    CHECK(test, rooms->next > 0);
    CHECK(test, clubd_kit_stopped());
}

static const watchbook_state *book_now(void) {
    uint32_t bytes = 0;
    const watchbook_state *book = hostsim_state(&clubd_kit_sim, CLUB_FRONT, "notify.watch", &bytes);
    return bytes == sizeof *book ? book : NULL;
}

static bool served_slowly(void) {
    if (!kit_ready(NULL) || !times_kit_ready(&clubd_kit_sim) || hostsim_serve_keys(&clubd_kit_sim) != 1) return false;
    if (hostsim_start(&clubd_kit_sim) != HOSTSIM_RUNNING || !clubd_kit_quiet()) return false;
    times_kit_micros_a_look = SLOW_LOOK_US;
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
    CHECK(test, served_slowly());
    check_the_alarm(test, book_now());
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WATCH_MS), HOSTSIM_RUNNING);
    book = book_now();
    CHECK(test, book != NULL);
    CHECK_EQ_U64(test, book == NULL ? 1 : book->past_count, 0);
    CHECK(test, clubd_kit_stopped() && times_kit_end());
}

CTEST_SUITE("clubd_watch",
            {"an_empty_book_of_sums_knows_nothing", t_an_empty_book_of_sums_knows_nothing},
            {"the_hours_are_taken_apart", t_the_hours_are_taken_apart},
            {"the_days_tell_how_the_file_grew", t_the_days_tell_how_the_file_grew},
            {"every_table_is_counted_once_an_hour_in_pieces", t_every_table_is_counted_once_an_hour_in_pieces},
            {"a_slow_program_opens_an_alarm_once", t_a_slow_program_opens_an_alarm_once})
