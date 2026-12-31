#include <string.h>

#include "apps/club/clubd/figures/clubd_figures.h"
#include "ctest/ctest.h"

enum { TODAY = 20816, HOUR_NOW = 14, NAMES = 13, PAGES_MORE = 11 };

static const int64_t DAY_S = 86400;
static const int64_t HOUR_S = 3600;
static const int64_t MICROS = 1000000;
static const int64_t NOW = TODAY * INT64_C(86400) + HOUR_NOW * INT64_C(3600) + 60;

static timesums sums;
static clubd_figures held;
static clubd_watch_rooms rooms;
static outside_status_status outside;

static void title_of(void *context, uint8_t kind, core_str_t name, core_buf_t *title) {
    if (context == &sums && kind == TIMEROW_PAGE) core_buf_put_str(title, name);
}

static clubd_figures_ask ask_now(void) {
    return (clubd_figures_ask){.sums = &sums, .outside = &outside, .rooms = &rooms, .title = title_of, .title_context = &sums,
                               .own_page = core_str_from_cstr("system"), .now_utc = NOW, .sums_known = true};
}

static void clear(void) {
    memset(&sums, 0, sizeof sums);
    memset(&rooms, 0, sizeof rooms);
    memset(&outside, 0, sizeof outside);
}

static void add(int64_t second, timerow_kind kind, const char *name, uint32_t whole_us) {
    timerow row = {.kind = (uint8_t)kind, .began_us = second * MICROS, .whole_us = whole_us, .own_us = whole_us};
    timerow_name(&row, core_str_from_cstr(name));
    timesums_add(&sums, &row);
}

static void grow(int64_t day, uint64_t log_bytes) {
    timelife life = {.kind = TIMELIFE_SWITCH, .began_us = day * DAY_S * MICROS + 1, .log_bytes = log_bytes};
    timesums_live(&sums, &life);
}

static void t_nothing_is_known_before_the_sums_are_read(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    clear();
    ask.sums_known = false;
    ask.outside = NULL;
    ask.rooms = NULL;
    clubd_figures_take(&held, &ask);
    CHECK(test, !held.facts.sums_known && held.facts.unread_day == SYSTEM_CARD_NOT_KNOWN && held.facts.unread_count == 0);
    CHECK_EQ_I64(test, held.facts.day_began_utc, TODAY * INT64_C(86400));
    CHECK_EQ_I64(test, held.facts.typical_us, SYSTEM_CARD_NOT_KNOWN);
    CHECK_EQ_I64(test, held.facts.file_bytes, SYSTEM_CARD_NOT_KNOWN);
    CHECK_EQ_I64(test, held.facts.days[0].day, TODAY - SYSTEM_CARD_DAYS);
    CHECK_EQ_I64(test, held.facts.days[6].count, SYSTEM_CARD_NOT_KNOWN);
    CHECK_EQ_I64(test, held.facts.services[0].silent_s, SYSTEM_CARD_NOT_KNOWN);
    CHECK_EQ_I64(test, held.facts.counted_utc, 0);
    CHECK_EQ_U64(test, held.facts.growth_usual_parts, WATCHRULES_GROWTH_USUAL_PARTS);
    CHECK_EQ_U64(test, held.facts.growth_begins_parts, WATCHRULES_GROWTH_BEGINS_PARTS);
}

static void t_what_people_asked_for_is_counted_and_nothing_else(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    clear();
    add(NOW - 60, TIMEROW_CALL, "money.get", 100000);
    add(NOW - 50, TIMEROW_PAGE, "money", 200000);
    add(NOW - 40, TIMEROW_PAGE, "system", 9000000);
    add(NOW - 30, TIMEROW_FILE, "", 8000000);
    add(NOW - 20, TIMEROW_MEASUREMENT, "", 7000000);
    add(NOW - 10, TIMEROW_TURN, "", 6000000);
    add(NOW - 5, TIMEROW_AHEAD, "nights", 9000000);
    clubd_figures_take(&held, &ask);
    CHECK_EQ_I64(test, held.facts.count, 2);
    CHECK_EQ_I64(test, held.facts.most_us, 200000);
    CHECK(test, held.facts.typical_us >= 100000 && held.facts.typical_us < 200000);
    CHECK_EQ_U64(test, held.facts.slowest_count, 2);
    CHECK(test, core_str_eq(held.facts.slowest[0].name, core_str_from_cstr("money")));
    CHECK(test, core_str_eq(held.facts.slowest[0].title, core_str_from_cstr("money")));
    CHECK_EQ_U64(test, held.facts.slowest[1].title.len, 0);
}

static void t_what_open_pages_ask_by_themselves_stands_apart(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    timerow row = {.kind = TIMEROW_MEASUREMENT, .ended = TIMEROW_WHOLE, .status = 200, .began_us = (NOW - 5) * MICROS, .whole_us = 300};
    clear();
    add(NOW - 60, TIMEROW_CALL, "money.get", 100000);
    timesums_add(&sums, &row);
    row.ended = TIMEROW_CUT;
    timesums_add(&sums, &row);
    row.status = 503;
    timesums_add(&sums, &row);
    timerow_name(&row, core_str_from_cstr("system"));
    timesums_add(&sums, &row);
    row.kind = TIMEROW_AHEAD;
    timesums_add(&sums, &row);
    clubd_figures_take(&held, &ask);
    CHECK(test, held.facts.count == 1 && held.facts.failed == 0 && held.facts.left == 0);
    CHECK(test, held.facts.by_itself == 4 && held.facts.by_itself_failed == 2);
}

static void t_the_ten_slowest_stand_in_order(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    char name[] = "page_a";
    clear();
    for (uint32_t index = 0; index < NAMES; index++) {
        name[sizeof name - 2u] = (char)('a' + index);
        add(NOW - 60, TIMEROW_PAGE, name, 1000u * (index * 5u % NAMES + 1u));
    }
    clubd_figures_take(&held, &ask);
    CHECK_EQ_U64(test, held.facts.slowest_count, SYSTEM_CARD_SLOWEST);
    CHECK_EQ_I64(test, held.facts.slowest[0].worst_us, 1000 * NAMES);
    for (uint32_t place = 1; place < held.facts.slowest_count; place++) {
        CHECK_EQ_I64(test, held.facts.slowest[place].worst_us, held.facts.slowest[place - 1].worst_us - 1000);
    }
}

static void t_the_day_the_recording_began_is_not_whole(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    clear();
    add(NOW - 3 * DAY_S, TIMEROW_CALL, "money.get", 1000);
    add(NOW - DAY_S, TIMEROW_CALL, "money.get", 1000);
    add(NOW - DAY_S + 1, TIMEROW_CALL, "money.get", 3000);
    clubd_figures_take(&held, &ask);
    CHECK(test, held.facts.days[4].count == 1 && !held.facts.days[4].whole);
    CHECK_EQ_I64(test, held.facts.days[5].count, SYSTEM_CARD_NOT_KNOWN);
    CHECK(test, held.facts.days[6].count == 2 && held.facts.days[6].whole);
    CHECK_EQ_I64(test, held.facts.days[6].most_us, 3000);
    CHECK_EQ_I64(test, held.facts.count, 0);
    add(NOW - 7 * DAY_S, TIMEROW_CALL, "money.get", 1000);
    clubd_figures_take(&held, &ask);
    CHECK(test, held.facts.days[0].count == 1 && held.facts.days[0].whole);
}

static void take_with_unread(int64_t day) {
    clubd_figures_ask ask = ask_now();
    ask.sums_known = false;
    ask.days_unread = timesums_day_bit(day);
    clubd_figures_take(&held, &ask);
}

static void fill_three_days(void) {
    clear();
    for (int64_t back = 0; back < 3; back++) {
        add(NOW - back * DAY_S, TIMEROW_CALL, "money.get", 1000);
        grow(TODAY - back, 5000 - (uint64_t)back * 1000);
    }
}

static void t_a_day_that_cannot_be_read_takes_only_its_own_figures_away(ctest_t *test) {
    fill_three_days();
    take_with_unread(TODAY - 2);
    CHECK(test, held.facts.unread_day == TODAY - 2 && held.facts.unread_count == 1);
    CHECK(test, held.facts.sums_known && held.facts.count == 1);
    CHECK_EQ_I64(test, held.facts.days[5].count, SYSTEM_CARD_NOT_KNOWN);
    CHECK(test, held.facts.days[6].count == 1 && held.facts.days[6].whole);
    CHECK(test, held.facts.days[6].grown_bytes == SYSTEM_CARD_NOT_KNOWN && held.facts.grown_bytes == 1000);
}

static void t_a_present_day_that_cannot_be_read_leaves_the_days_before_it(ctest_t *test) {
    fill_three_days();
    take_with_unread(TODAY);
    CHECK(test, held.facts.unread_day == TODAY && !held.facts.sums_known);
    CHECK(test, held.facts.count == 0 && held.facts.slowest_count == 0 && held.facts.typical_us == SYSTEM_CARD_NOT_KNOWN);
    CHECK_EQ_I64(test, held.facts.file_bytes, SYSTEM_CARD_NOT_KNOWN);
    CHECK_EQ_I64(test, held.facts.days[6].count, 1);
    CHECK_EQ_I64(test, held.facts.days[6].grown_bytes, 1000);
}

static void t_since_when_it_runs_is_known_only_when_every_day_is_read(ctest_t *test) {
    static const uint8_t unread[] = {0, 1, 1 << 3, UINT8_MAX};
    timelife life = {.kind = TIMELIFE_STOP, .began_us = (NOW - 90) * MICROS};
    clubd_figures_ask ask = ask_now();
    clear();
    timesums_live(&sums, &life);
    life = (timelife){.kind = TIMELIFE_START, .began_us = (NOW - 60) * MICROS};
    timesums_live(&sums, &life);
    clubd_figures_take(&held, &ask);
    CHECK(test, held.facts.since_utc == NOW - 60 && held.facts.away_ms == 30000 && held.facts.away_most_ms == SYSTEM_CARD_NOT_KNOWN);
    ask.sums_known = false;
    for (size_t index = 0; index < sizeof unread; index++) {
        ask.days_unread = unread[index];
        sums.life.killed = index % 2 == 0;
        clubd_figures_take(&held, &ask);
        CHECK_EQ_I64(test, held.facts.since_utc, 0);
        CHECK(test, held.facts.away_ms == SYSTEM_CARD_NOT_KNOWN && held.facts.away_most_ms == SYSTEM_CARD_NOT_KNOWN);
    }
}

static void t_the_shares_are_a_hundred_together(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    timerow row = {.kind = TIMEROW_CALL, .began_us = NOW * MICROS, .whole_us = 700, .wait_us = 100, .own_us = 100, .sync_us = 100, .send_us = 100,
                   .outside_us = 100, .still_us = 100, .reader_us = 100};
    int64_t whole = 0;
    clear();
    timerow_name(&row, core_str_from_cstr("money.get"));
    timesums_add(&sums, &row);
    clubd_figures_take(&held, &ask);
    for (uint32_t part = 0; part < SYSTEM_CARD_PARTS; part++) {
        CHECK(test, held.facts.parts[part] == 16 || held.facts.parts[part] == 17);
        whole += held.facts.parts[part];
    }
    CHECK_EQ_I64(test, whole, 100);
}

static void t_the_file_grows_by_days(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    clear();
    grow(TODAY - 2, 1000);
    grow(TODAY - 1, 1500);
    grow(TODAY, 1700);
    clubd_figures_take(&held, &ask);
    CHECK_EQ_I64(test, held.facts.file_bytes, 1700);
    CHECK_EQ_I64(test, held.facts.grown_bytes, 200);
    CHECK_EQ_I64(test, held.facts.days[6].grown_bytes, 500);
    CHECK_EQ_I64(test, held.facts.days[5].grown_bytes, SYSTEM_CARD_NOT_KNOWN);
    CHECK_EQ_I64(test, held.facts.since_utc, TODAY * DAY_S);
}

static void t_only_the_hours_of_today_are_waits_of_today(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    timerow row = {.kind = TIMEROW_TURN, .began_us = NOW * MICROS, .whole_us = 900000, .outside_us = 500000};
    clear();
    timesums_add(&sums, &row);
    row.began_us -= HOUR_NOW * HOUR_S * MICROS;
    row.outside_us = 700000;
    timesums_add(&sums, &row);
    row.began_us -= HOUR_S * MICROS;
    row.outside_us = 800000;
    timesums_add(&sums, &row);
    clubd_figures_take(&held, &ask);
    CHECK_EQ_I64(test, held.facts.outside_hour_ms, 500);
    CHECK_EQ_I64(test, held.facts.outside_day_ms, 1200);
    CHECK_EQ_I64(test, held.facts.outside_worst_ms, 700);
}

static void t_a_service_is_late_only_by_its_own_measure(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    clear();
    for (uint32_t place = 0; place < SYSTEM_CARD_SERVICES; place++) outside.adapters[place] = (outside_status_adapter){.last_ok_s = NOW - 2400};
    clubd_figures_take(&held, &ask);
    CHECK_EQ_I64(test, held.facts.services[OUTSIDE_STATUS_ICASH].answer, SYSTEM_CARD_ANSWERED);
    CHECK_EQ_I64(test, held.facts.services[OUTSIDE_STATUS_ACCESS].answer, SYSTEM_CARD_ANSWERED);
    CHECK_EQ_I64(test, held.facts.services[OUTSIDE_STATUS_D1].answer, SYSTEM_CARD_LATE);
    CHECK_EQ_I64(test, held.facts.services[OUTSIDE_STATUS_VIVA].answer, SYSTEM_CARD_ANSWERED);
    CHECK_EQ_I64(test, held.facts.services[OUTSIDE_STATUS_VIVA].silent_s, 2400);
}

static void t_a_service_after_a_start(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    timelife life = {.kind = TIMELIFE_START, .began_us = (NOW - 6000) * MICROS};
    clear();
    timesums_live(&sums, &life);
    outside.adapters[OUTSIDE_STATUS_VIVA] = (outside_status_adapter){.started_s = NOW - 5999};
    outside.adapters[OUTSIDE_STATUS_ACCESS] = (outside_status_adapter){.started_s = NOW - 9, .last_ok_s = NOW - 50, .last_failure_s = NOW - 8};
    clubd_figures_take(&held, &ask);
    CHECK_EQ_I64(test, held.facts.services[OUTSIDE_STATUS_ICASH].answer, SYSTEM_CARD_NOT_YET);
    CHECK_EQ_I64(test, held.facts.services[OUTSIDE_STATUS_VIVA].answer, SYSTEM_CARD_LATE);
    CHECK_EQ_I64(test, held.facts.services[OUTSIDE_STATUS_VIVA].silent_s, 6000);
    CHECK_EQ_I64(test, held.facts.services[OUTSIDE_STATUS_ACCESS].answer, SYSTEM_CARD_REFUSED);
}

static void t_a_stop_without_a_word_has_only_a_most(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    timelife life = {.kind = TIMELIFE_START, .began_us = (NOW - 9000) * MICROS};
    clear();
    timesums_live(&sums, &life);
    life.began_us = (NOW - 5400) * MICROS;
    timesums_live(&sums, &life);
    clubd_figures_take(&held, &ask);
    CHECK_EQ_I64(test, held.facts.away_ms, SYSTEM_CARD_NOT_KNOWN);
    CHECK_EQ_I64(test, held.facts.away_most_ms, 3600000);
}

static void t_the_fullest_tables_come_first(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    clear();
    rooms.count = SYSTEM_CARD_TABLES + 3u;
    rooms.counted_us = NOW * MICROS;
    for (uint32_t place = 0; place < rooms.count; place++) rooms.tables[place].percent = watchrules_known(CLUBD_FIGURES_FULL_PERCENT - 1 + place);
    clubd_figures_take(&held, &ask);
    CHECK_EQ_U64(test, held.facts.tables_counted, rooms.count);
    CHECK_EQ_I64(test, held.facts.counted_utc, NOW);
    CHECK_EQ_U64(test, held.facts.table_count, SYSTEM_CARD_TABLES);
    CHECK_EQ_U64(test, held.facts.tables[0].percent, CLUBD_FIGURES_FULL_PERCENT + PAGES_MORE);
    CHECK_EQ_U64(test, held.facts.tables[SYSTEM_CARD_TABLES - 1].percent, CLUBD_FIGURES_FULL_PERCENT + 2u);
}

static void t_unknown_room_is_not_counted_and_unknown_percent_is_not_zero(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    clear();
    rooms.count = 1;
    rooms.tables[0] = (watchrules_table){.name = core_str_from_cstr("pos.menu items"), .percent = {.value = 70, .known = false}};
    clubd_figures_take(&held, &ask);
    CHECK_EQ_I64(test, held.facts.counted_utc, 0);
    rooms.counted_us = NOW * MICROS;
    clubd_figures_take(&held, &ask);
    CHECK_EQ_U64(test, held.facts.tables_counted, 0);
    CHECK(test, held.facts.table_count == 1 && (int64_t)held.facts.tables[0].percent == SYSTEM_CARD_NOT_KNOWN);
    rooms.tables[0] = (watchrules_table){0};
    clubd_figures_take(&held, &ask);
    CHECK(test, held.facts.counted_utc == 0 && held.facts.table_count == 0);
}

static void t_room_states_zero_good_and_bad(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    clear();
    rooms.counted_us = NOW * MICROS;
    rooms.count = 2;
    rooms.tables[0] = (watchrules_table){0};
    rooms.tables[1] = (watchrules_table){.name = core_str_from_cstr("pos.menu items"), .percent = watchrules_known(0)};
    clubd_figures_take(&held, &ask);
    CHECK(test, held.facts.counted_utc == NOW && held.facts.tables_counted == 1 && held.facts.table_count == 0);
    rooms.tables[1].percent = watchrules_known(50);
    clubd_figures_take(&held, &ask);
    CHECK(test, held.facts.tables_counted == 1 && held.facts.table_count == 0);
    rooms.tables[1].percent = watchrules_known(85);
    clubd_figures_take(&held, &ask);
    CHECK(test, held.facts.table_count == 1 && (int64_t)held.facts.tables[0].percent == 85);
}

static void t_outside_missing_differs_from_not_asked_yet(ctest_t *test) {
    clubd_figures_ask ask = ask_now();
    clear();
    ask.outside = NULL;
    clubd_figures_take(&held, &ask);
    CHECK(test, held.facts.services[0].answer != SYSTEM_CARD_NOT_YET);
    ask.outside = &outside;
    clubd_figures_take(&held, &ask);
    CHECK_EQ_I64(test, held.facts.services[0].answer, SYSTEM_CARD_NOT_YET);
    outside.adapters[0].last_ok_s = NOW - 60;
    clubd_figures_take(&held, &ask);
    CHECK_EQ_I64(test, held.facts.services[0].answer, SYSTEM_CARD_ANSWERED);
    outside.adapters[0].last_failure_s = NOW - 10;
    clubd_figures_take(&held, &ask);
    CHECK_EQ_I64(test, held.facts.services[0].answer, SYSTEM_CARD_REFUSED);
}

CTEST_SUITE("clubd_figures",
            {"unknown_room_is_not_counted_and_unknown_percent_is_not_zero", t_unknown_room_is_not_counted_and_unknown_percent_is_not_zero},
            {"room_states_zero_good_and_bad", t_room_states_zero_good_and_bad},
            {"outside_missing_differs_from_not_asked_yet", t_outside_missing_differs_from_not_asked_yet},
            {"a_stop_without_a_word_has_only_a_most", t_a_stop_without_a_word_has_only_a_most},
            {"nothing_is_known_before_the_sums_are_read", t_nothing_is_known_before_the_sums_are_read},
            {"what_people_asked_for_is_counted_and_nothing_else", t_what_people_asked_for_is_counted_and_nothing_else},
            {"what_open_pages_ask_by_themselves_stands_apart", t_what_open_pages_ask_by_themselves_stands_apart},
            {"the_ten_slowest_stand_in_order", t_the_ten_slowest_stand_in_order},
            {"the_day_the_recording_began_is_not_whole", t_the_day_the_recording_began_is_not_whole},
            {"a_day_that_cannot_be_read_takes_only_its_own_figures_away", t_a_day_that_cannot_be_read_takes_only_its_own_figures_away},
            {"a_present_day_that_cannot_be_read_leaves_the_days_before_it", t_a_present_day_that_cannot_be_read_leaves_the_days_before_it},
            {"since_when_it_runs_is_known_only_when_every_day_is_read", t_since_when_it_runs_is_known_only_when_every_day_is_read},
            {"the_shares_are_a_hundred_together", t_the_shares_are_a_hundred_together},
            {"the_file_grows_by_days", t_the_file_grows_by_days},
            {"only_the_hours_of_today_are_waits_of_today", t_only_the_hours_of_today_are_waits_of_today},
            {"a_service_is_late_only_by_its_own_measure", t_a_service_is_late_only_by_its_own_measure},
            {"a_service_after_a_start", t_a_service_after_a_start},
            {"the_fullest_tables_come_first", t_the_fullest_tables_come_first})
