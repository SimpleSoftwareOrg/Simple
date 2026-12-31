#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/reqtime/sums/timesums.h"

enum { DAY = 20833, NAME_ROOM = 16 };

static const int64_t DAY_US = INT64_C(86400000000);
static const int64_t HOUR_US = INT64_C(3600000000);
static const int64_t BEGIN_US = INT64_C(1799971200000000);

static timesums sums;

static timerow row_of(timerow_kind kind, const char *name, int64_t after_us, uint32_t whole_us) {
    timerow row = {.kind = kind & UINT8_MAX, .ended = TIMEROW_WHOLE, .began_us = BEGIN_US + after_us, .whole_us = whole_us, .own_us = whole_us};
    timerow_name(&row, core_str_from_cstr(name));
    return row;
}

static void add(timerow_kind kind, const char *name, int64_t after_us, uint32_t whole_us) {
    timerow row = row_of(kind, name, after_us, whole_us);
    timesums_add(&sums, &row);
}

static void live(timelife_kind kind, int64_t after_us, uint64_t log_bytes) {
    timelife life = {.kind = kind & UINT8_MAX, .ended = TIMEROW_WHOLE, .began_us = BEGIN_US + after_us, .log_bytes = log_bytes};
    timesums_live(&sums, &life);
}

static uint32_t place_of(timerow_kind kind, const char *name) {
    timerow wanted = row_of(kind, name, 0, 0);
    for (uint32_t place = 0; place < TIMESUMS_NAMES; place++) {
        const timesums_name *held = &sums.names[place];
        if (held->used && held->kind == wanted.kind && memcmp(held->text, wanted.name, sizeof held->text) == 0) return place;
    }
    return TIMESUMS_NAMES;
}

static void t_the_classes_cover_every_length_without_a_gap(ctest_t *test) {
    CHECK_EQ_U64(test, timesums_class(0), 0);
    CHECK_EQ_U64(test, timesums_border(0), 256);
    CHECK_EQ_U64(test, timesums_border(1), 384);
    CHECK_EQ_U64(test, timesums_border(2), 512);
    for (uint32_t index = 0; index + 1u < TIMESUMS_CLASSES; index++) {
        CHECK_EQ_U64(test, timesums_class(timesums_border(index) - 1u), index);
        CHECK_EQ_U64(test, timesums_class(timesums_border(index)), index + 1u);
    }
    CHECK_EQ_U64(test, timesums_class(UINT32_MAX), TIMESUMS_CLASSES - 1u);
    CHECK_EQ_U64(test, timesums_border(TIMESUMS_CLASSES - 1u), UINT32_MAX);
}

static void t_a_name_has_its_count_its_worst_and_its_most(ctest_t *test) {
    const timesums_day *day;
    uint32_t place;
    memset(&sums, 0, sizeof sums);
    for (uint32_t index = 0; index < 95; index++) add(TIMEROW_CALL, "calendar.upcoming", index, 1000);
    for (uint32_t index = 0; index < 5; index++) add(TIMEROW_CALL, "calendar.upcoming", index, 900000);
    add(TIMEROW_PAGE, "calendar.upcoming", 0, 1);
    day = timesums_day_of(&sums, DAY);
    place = place_of(TIMEROW_CALL, "calendar.upcoming");
    CHECK(test, day != NULL && place < TIMESUMS_NAMES);
    if (day == NULL || place >= TIMESUMS_NAMES) return;
    CHECK_EQ_U64(test, day->totals[place].count, 100);
    CHECK_EQ_U64(test, day->totals[place].worst_us, 900000);
    CHECK_EQ_U64(test, day->totals[place].own_us, 95000 + 4500000);
    CHECK_EQ_U64(test, timesums_most(day, place, 50), 1024);
    CHECK_EQ_U64(test, timesums_most(day, place, 95), 1024);
    CHECK_EQ_U64(test, timesums_most(day, place, 96), 900000);
    CHECK_EQ_U64(test, sums.requests, 101);
}

static void t_the_ninth_day_takes_the_place_of_the_first(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    for (int64_t day = 0; day < TIMESUMS_DAYS; day++) add(TIMEROW_CALL, day == 0 ? "first" : "later", day * DAY_US, 1);
    CHECK(test, timesums_day_of(&sums, DAY) != NULL && place_of(TIMEROW_CALL, "first") < TIMESUMS_NAMES);
    add(TIMEROW_CALL, "later", TIMESUMS_DAYS * DAY_US, 1);
    CHECK(test, timesums_day_of(&sums, DAY) == NULL && timesums_day_of(&sums, DAY + TIMESUMS_DAYS) != NULL);
    CHECK_EQ_U64(test, place_of(TIMEROW_CALL, "first"), TIMESUMS_NAMES);
    add(TIMEROW_CALL, "first", 0, 1);
    CHECK_EQ_U64(test, place_of(TIMEROW_CALL, "first"), TIMESUMS_NAMES);
}

static void t_a_name_without_a_place_is_only_counted(ctest_t *test) {
    char name[NAME_ROOM];
    memset(&sums, 0, sizeof sums);
    for (uint32_t index = 0; index < TIMESUMS_NAMES + 2; index++) {
        snprintf(name, sizeof name, "name.%u", (unsigned)index);
        add(TIMEROW_CALL, name, 0, 1);
    }
    CHECK_EQ_U64(test, sums.unnamed, 2);
    CHECK_EQ_U64(test, sums.requests, TIMESUMS_NAMES + 2);
}

static void t_an_hour_holds_its_waits_and_its_long_turns(ctest_t *test) {
    const timesums_hour *hour;
    timerow row = row_of(TIMEROW_TURN, "https", 0, 700000);
    memset(&sums, 0, sizeof sums);
    timesums_add(&sums, &row);
    row.calls = 1;
    row.outside_us = 600000;
    timesums_add(&sums, &row);
    row = row_of(TIMEROW_CALL, "a", 0, 5);
    row.failed = 1;
    timesums_add(&sums, &row);
    hour = timesums_hour_of(&sums, BEGIN_US / HOUR_US);
    CHECK(test, hour != NULL);
    if (hour == NULL) return;
    CHECK(test, hour->long_turns == 1 && hour->long_waits == 1 && hour->requests == 1 && hour->failed == 1);
    CHECK_EQ_U64(test, hour->outside_us, 600000);
    CHECK_EQ_U64(test, hour->worst_wait_us, 600000);
    CHECK(test, timesums_hour_of(&sums, BEGIN_US / HOUR_US + TIMESUMS_HOURS) == NULL);
}

static void t_the_questions_of_an_open_page_push_no_slow_request_out(ctest_t *test) {
    const timesums_hour *hour;
    timerow question = row_of(TIMEROW_MEASUREMENT, "", 0, 300);
    memset(&sums, 0, sizeof sums);
    add(TIMEROW_PAGE, "tonight", 0, 2000000);
    question.ended = TIMEROW_CUT;
    for (uint32_t index = 0; index < 2 * TIMESUMS_LAST; index++) timesums_add(&sums, &question);
    add(TIMEROW_FILE, "", 0, 3000000);
    add(TIMEROW_KEYS, "", 0, 3000000);
    hour = timesums_hour_of(&sums, BEGIN_US / HOUR_US);
    CHECK_EQ_U64(test, timesums_slow_count(&sums), 1);
    CHECK(test, hour != NULL && hour->requests == 1 && hour->failed == 0 && hour->slow == 1 && hour->long_turns == 0);
}

static void t_a_fault_of_ours_is_a_failed_look_and_a_left_one_is_not(ctest_t *test) {
    static const struct {
        uint16_t status;
        uint8_t ended;
        uint32_t failed;
        uint32_t left;
    } cases[] = {{200, TIMEROW_WHOLE, 0, 0}, {404, TIMEROW_WHOLE, 0, 0}, {499, TIMEROW_UNKNOWN, 0, 0}, {500, TIMEROW_WHOLE, 1, 0},
                 {503, TIMEROW_CUT, 1, 0},   {200, TIMEROW_CUT, 0, 1},   {0, TIMEROW_UNANSWERED, 0, 1}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const timesums_hour *hour;
        timerow row = row_of(TIMEROW_PAGE, "tonight", 0, 2000000);
        memset(&sums, 0, sizeof sums);
        row.status = cases[index].status;
        row.ended = cases[index].ended;
        timesums_add(&sums, &row);
        hour = timesums_hour_of(&sums, BEGIN_US / HOUR_US);
        CHECK_EQ_U64(test, hour == NULL ? 9 : hour->failed, cases[index].failed);
        CHECK_EQ_U64(test, hour == NULL ? 9 : hour->left, cases[index].left);
        CHECK_EQ_U64(test, hour == NULL ? 9 : hour->slow, 1);
        CHECK_EQ_U64(test, timesums_day_of(&sums, DAY)->totals[place_of(TIMEROW_PAGE, "tonight")].left, cases[index].left);
        CHECK_EQ_U64(test, timesums_day_of(&sums, DAY)->totals[place_of(TIMEROW_PAGE, "tonight")].failed, cases[index].failed);
    }
}

static void t_a_look_that_the_page_gave_up_failed(ctest_t *test) {
    static const struct {
        timerow_end ended;
        uint32_t whole_us;
        uint32_t longest_us;
        uint32_t reader_us;
        uint32_t failed;
        uint32_t left;
    } cases[] = {{TIMEROW_UNANSWERED, 20000000, 0, 0, 1, 0},       {TIMEROW_UNANSWERED, 900, 30000000, 0, 1, 0},
                 {TIMEROW_CUT, 12000000, 8000000, 0, 1, 0},        {TIMEROW_WHOLE, 900, 30000000, 0, 1, 0},
                 {TIMEROW_CUT, 17999999, 0, 0, 0, 1},              {TIMEROW_CUT, 17999999, 1, 0, 1, 0},
                 {TIMEROW_CUT, UINT32_MAX, UINT32_MAX, 0, 1, 0},   {TIMEROW_UNANSWERED, 2000000, 0, 0, 0, 1},
                 {TIMEROW_CUT, 31000000, 1000, 30000000, 0, 1},    {TIMEROW_WHOLE, 40000000, 0, 39000000, 0, 0}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const timesums_hour *hour;
        timerow row = row_of(TIMEROW_PAGE, "tonight", 0, cases[index].whole_us);
        memset(&sums, 0, sizeof sums);
        row.ended = cases[index].ended & UINT8_MAX;
        row.longest_us = cases[index].longest_us;
        row.reader_us = cases[index].reader_us;
        timesums_add(&sums, &row);
        hour = timesums_hour_of(&sums, BEGIN_US / HOUR_US);
        CHECK_EQ_U64(test, hour == NULL ? 9 : hour->failed, cases[index].failed);
        CHECK_EQ_U64(test, hour == NULL ? 9 : hour->left, cases[index].left);
    }
}

static void t_a_press_or_a_call_without_a_whole_answer_failed(ctest_t *test) {
    static const timerow_kind kinds[] = {TIMEROW_CALL, TIMEROW_PRESS, TIMEROW_MEDIA};
    memset(&sums, 0, sizeof sums);
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        timerow row = row_of(kinds[index], "a", 0, 5);
        row.ended = index == 0 ? TIMEROW_CUT : TIMEROW_UNANSWERED;
        timesums_add(&sums, &row);
    }
    CHECK_EQ_U64(test, timesums_hour_of(&sums, BEGIN_US / HOUR_US)->failed, 3);
    CHECK_EQ_U64(test, timesums_hour_of(&sums, BEGIN_US / HOUR_US)->left, 0);
}

static void t_only_our_own_time_makes_a_request_slow(ctest_t *test) {
    timerow row = row_of(TIMEROW_CALL, "a", 7, 3000000);
    memset(&sums, 0, sizeof sums);
    row.own_us = 0;
    row.outside_us = 2000000;
    row.reader_us = 1000000;
    timesums_add(&sums, &row);
    CHECK_EQ_U64(test, timesums_slow_count(&sums), 0);
    row.wait_us = 1000001;
    timesums_add(&sums, &row);
    CHECK_EQ_U64(test, timesums_slow_count(&sums), 1);
    CHECK_EQ_I64(test, sums.slow_seen_us, BEGIN_US + 7);
    for (uint32_t index = 1; index < TIMESUMS_LAST; index++) add(TIMEROW_CALL, "a", index, 1);
    CHECK_EQ_U64(test, timesums_slow_count(&sums), 1);
    add(TIMEROW_CALL, "a", 0, 1);
    CHECK_EQ_U64(test, timesums_slow_count(&sums), 0);
}

static void t_offline_is_from_the_stop_to_the_start(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    live(TIMELIFE_START, 0, 100);
    CHECK(test, !sums.life.known);
    live(TIMELIFE_STOP, 5000000, 200);
    live(TIMELIFE_START, 17000000, 200);
    CHECK(test, sums.life.known && !sums.life.killed);
    CHECK_EQ_I64(test, sums.life.offline_us, 12000000);
    CHECK_EQ_U64(test, timesums_day_of(&sums, DAY)->log_bytes, 200);
}

static void t_without_a_stop_offline_is_not_known_but_has_a_most(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    live(TIMELIFE_START, 0, 100);
    add(TIMEROW_CALL, "a", 1000000, 500000);
    live(TIMELIFE_START, 4500000, 100);
    CHECK(test, !sums.life.known && sums.life.killed);
    CHECK_EQ_I64(test, sums.life.offline_us, 3000000);
}

static int64_t grown_on(int64_t day) {
    int64_t bytes = -1;
    return timesums_grown(&sums, day, &bytes) ? bytes : -1;
}

static void t_growth_is_divided_by_the_time_between_two_sizes(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    live(TIMELIFE_START, 8 * HOUR_US, 1000000000);
    CHECK_EQ_I64(test, grown_on(DAY), -1);
    live(TIMELIFE_START, 45 * HOUR_US, 1080200000);
    CHECK_EQ_I64(test, grown_on(DAY + 1), 52021621);
    memset(&sums, 0, sizeof sums);
    for (int64_t hour = 0; hour < 72; hour++) live(TIMELIFE_SIZE, hour * HOUR_US, 1000000000u + (uint64_t)hour * 2000000u);
    CHECK_EQ_I64(test, grown_on(DAY + 1), 48000000);
    CHECK_EQ_I64(test, grown_on(DAY + 2), 48000000);
    CHECK_EQ_I64(test, grown_on(DAY + 3), -1);
    live(TIMELIFE_SIZE, 72 * HOUR_US, 1172000000);
    CHECK_EQ_I64(test, grown_on(DAY + 3), 30000000);
    CHECK_EQ_U64(test, sums.life.row.kind, 0);
}

static void t_a_switch_is_a_new_version_and_never_offline(ctest_t *test) {
    memset(&sums, 0, sizeof sums);
    live(TIMELIFE_STOP, 0, 100);
    live(TIMELIFE_START, 2000000, 100);
    live(TIMELIFE_SWITCH, 9000000, 150);
    CHECK_EQ_I64(test, sums.life.offline_us, 2000000);
    CHECK_EQ_U64(test, sums.life.row.kind, TIMELIFE_SWITCH);
    live(TIMELIFE_STOP, 10000000, 150);
    CHECK_EQ_U64(test, sums.life.row.kind, TIMELIFE_SWITCH);
}

static void t_the_version_follows_the_start_and_changes_nothing_else(ctest_t *test) {
    timelife version = {.kind = TIMELIFE_VERSION, .ended = TIMEROW_WHOLE, .began_us = DAY * DAY_US + 9000000, .log_bytes = 150};
    int64_t began;
    memset(&sums, 0, sizeof sums);
    live(TIMELIFE_STOP, 0, 100);
    live(TIMELIFE_START, 2000000, 100);
    began = sums.life.row.began_us;
    timelife_digits(version.host, core_str_from_cstr("0123456789ab"));
    timelife_digits(version.application, core_str_from_cstr("ba9876543210"));
    timesums_live(&sums, &version);
    CHECK(test, sums.life.row.kind == TIMELIFE_START && sums.life.row.began_us == began && sums.life.offline_us == 2000000);
    CHECK_EQ_MEM(test, sums.life.row.host, TIMELIFE_DIGITS, "0123456789ab", TIMELIFE_DIGITS);
    CHECK_EQ_MEM(test, sums.life.row.application, TIMELIFE_DIGITS, "ba9876543210", TIMELIFE_DIGITS);
}

static void t_ahead_looks_are_left_out_of_every_sum(ctest_t *test) {
    timerow row = row_of(TIMEROW_AHEAD, "nights", 0, 9000000);
    memset(&sums, 0, sizeof sums);
    row.status = 503;
    row.failed = 1;
    timesums_add(&sums, &row);
    CHECK_EQ_U64(test, sums.requests, 0);
    CHECK_EQ_U64(test, sums.unnamed, 0);
    CHECK_EQ_U64(test, timesums_slow_count(&sums), 0);
    CHECK(test, timesums_day_of(&sums, DAY) == NULL && timesums_hour_of(&sums, BEGIN_US / HOUR_US) == NULL);
}

CTEST_SUITE("timesums", {"the_classes_cover_every_length_without_a_gap", t_the_classes_cover_every_length_without_a_gap},
            {"ahead_looks_are_left_out_of_every_sum", t_ahead_looks_are_left_out_of_every_sum},
            {"a_name_has_its_count_its_worst_and_its_most", t_a_name_has_its_count_its_worst_and_its_most},
            {"the_ninth_day_takes_the_place_of_the_first", t_the_ninth_day_takes_the_place_of_the_first},
            {"a_name_without_a_place_is_only_counted", t_a_name_without_a_place_is_only_counted},
            {"an_hour_holds_its_waits_and_its_long_turns", t_an_hour_holds_its_waits_and_its_long_turns},
            {"the_questions_of_an_open_page_push_no_slow_request_out", t_the_questions_of_an_open_page_push_no_slow_request_out},
            {"a_fault_of_ours_is_a_failed_look_and_a_left_one_is_not", t_a_fault_of_ours_is_a_failed_look_and_a_left_one_is_not},
            {"a_look_that_the_page_gave_up_failed", t_a_look_that_the_page_gave_up_failed},
            {"a_press_or_a_call_without_a_whole_answer_failed", t_a_press_or_a_call_without_a_whole_answer_failed},
            {"only_our_own_time_makes_a_request_slow", t_only_our_own_time_makes_a_request_slow},
            {"offline_is_from_the_stop_to_the_start", t_offline_is_from_the_stop_to_the_start},
            {"without_a_stop_offline_is_not_known_but_has_a_most", t_without_a_stop_offline_is_not_known_but_has_a_most},
            {"growth_is_divided_by_the_time_between_two_sizes", t_growth_is_divided_by_the_time_between_two_sizes},
            {"a_switch_is_a_new_version_and_never_offline", t_a_switch_is_a_new_version_and_never_offline},
            {"the_version_follows_the_start_and_changes_nothing_else", t_the_version_follows_the_start_and_changes_nothing_else})
