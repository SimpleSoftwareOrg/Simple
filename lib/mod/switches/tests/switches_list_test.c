#include "ctest/ctest.h"
#include "lib/mod/switches/tests/switches_bench.h"

static const int64_t day_us = 86400000000;
static const switches_entry *offered[SWITCHES_MOST];
static switches_new list[SWITCHES_MOST];

static uint32_t take_out(int64_t now_us) {
    return switches_to_take_out(switches_bench_book(), now_us, offered, SWITCHES_MOST);
}

static bool set_at(const char *name, uint8_t state, int64_t time_us) {
    switches_set event = switches_bench_order(state, SWITCHES_BENCH_PERSON, RELROUTE_WHOLE);
    return switches_bench_set_with(&event, name, time_us) == EVTEST_OK;
}

static void t_switches_for_lists_what_is_on_for_this_person_only(ctest_t *test) {
    const switches_next next[] = {{core_str_from_cstr("new_till"), SWITCHES_TO_A_SHARE}};
    switches_asker asker = {.customer = SWITCHES_BENCH_PERSON, .next = next, .next_count = 1};
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK_EQ_U64(test, switches_for(switches_bench_book(), &asker, list, SWITCHES_MOST), 0);
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK(test, switches_bench_set("new_till", SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK_EQ_U64(test, switches_for(switches_bench_book(), &asker, list, SWITCHES_MOST), 2);
    CHECK(test, core_str_eq(list[0].name, core_str_from_cstr("cheaper_tea")));
    CHECK(test, core_str_eq(list[0].about, core_str_from_cstr("Tea costs less in the evening.")));
    CHECK_EQ_U64(test, list[0].reach, SWITCHES_REACH_UNKNOWN);
    CHECK_EQ_U64(test, list[1].reach, SWITCHES_TO_A_SHARE);
    CHECK_EQ_U64(test, switches_for(switches_bench_book(), &asker, list, 1), 1);
    CHECK(test, switches_bench_set("new_till", SWITCHES_SHARE, 0, RELROUTE_WHOLE));
    CHECK_EQ_U64(test, switches_for(switches_bench_book(), &asker, list, SWITCHES_MOST), 1);
    asker.customer = SWITCHES_BENCH_PERSON + 1;
    CHECK_EQ_U64(test, switches_for(switches_bench_book(), &asker, list, SWITCHES_MOST), 0);
    asker.customer = 0;
    CHECK_EQ_U64(test, switches_for(switches_bench_book(), &asker, list, SWITCHES_MOST), 0);
}

static void t_a_switch_fully_on_for_90_days_is_offered(ctest_t *test) {
    const int64_t on_us = switches_bench_t0 + day_us;
    const int64_t end_us = on_us + SWITCHES_TAKE_OUT_DAYS * day_us;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, set_at("cheaper_tea", SWITCHES_ALL, on_us) && set_at("cheaper_tea", SWITCHES_ALL, on_us + day_us));
    CHECK(test, set_at("new_till", SWITCHES_SHARE, switches_bench_t0));
    CHECK_EQ_U64(test, take_out(end_us - 1), 1);
    CHECK(test, core_str_eq(core_str_from_cstr("door_sign"), (core_str_t){offered[0]->row.name, offered[0]->row.name_bytes}));
    CHECK_EQ_U64(test, take_out(end_us), 2);
    CHECK_EQ_U64(test, switches_to_take_out(switches_bench_book(), end_us, offered, 1), 1);
    CHECK_EQ_U64(test, take_out(switches_bench_t0 - 1), 0);
}

static void t_a_break_starts_the_90_days_again(ctest_t *test) {
    const int64_t end_us = switches_bench_t0 + SWITCHES_TAKE_OUT_DAYS * day_us;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, set_at("door_sign", SWITCHES_ONE_PERSON, switches_bench_t0 + 1));
    CHECK_EQ_U64(test, take_out(end_us), 0);
    CHECK(test, set_at("door_sign", SWITCHES_ALL, switches_bench_t0 + 2));
    CHECK_EQ_U64(test, take_out(end_us + 1), 0);
    CHECK_EQ_U64(test, take_out(end_us + 2), 1);
}

static void t_a_break_between_two_starts_starts_the_90_days_again(ctest_t *test) {
    static const switches_code closed[] = {{"door_sign", "The sign at the door says open.", false}};
    const switches_table other = {.codes = closed, .count = 1};
    const int64_t end_us = switches_bench_t0 + SWITCHES_TAKE_OUT_DAYS * day_us;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_restart(&other, switches_bench_t0 + 1));
    CHECK_EQ_U64(test, take_out(end_us), 0);
    CHECK(test, switches_bench_restart(&switches_bench_table, switches_bench_t0 + 2));
    CHECK_EQ_U64(test, take_out(end_us + 1), 0);
    CHECK_EQ_U64(test, take_out(end_us + 2), 1);
}

static void t_the_time_a_switch_is_absent_does_not_count(ctest_t *test) {
    const switches_table none = {.codes = NULL, .count = 0};
    const int64_t end_us = switches_bench_t0 + SWITCHES_TAKE_OUT_DAYS * day_us;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_restart(&none, switches_bench_t0 + 10 * day_us));
    CHECK(test, switches_bench_restart(&none, switches_bench_t0 + 20 * day_us));
    CHECK_EQ_U64(test, take_out(end_us), 0);
    CHECK(test, switches_bench_restart(&switches_bench_table, switches_bench_t0 + 40 * day_us));
    CHECK_EQ_U64(test, take_out(end_us + 30 * day_us - 1), 0);
    CHECK_EQ_U64(test, take_out(end_us + 30 * day_us), 1);
}

static void t_a_clock_that_went_back_gives_no_days(ctest_t *test) {
    const switches_table none = {.codes = NULL, .count = 0};
    const int64_t end_us = switches_bench_t0 + SWITCHES_TAKE_OUT_DAYS * day_us;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_restart(&none, switches_bench_t0 + 10 * day_us));
    CHECK(test, switches_bench_restart(&switches_bench_table, switches_bench_t0 + 5 * day_us));
    CHECK_EQ_U64(test, take_out(end_us - 1), 0);
    CHECK_EQ_U64(test, take_out(end_us), 1);
}

static void t_a_clock_of_1970_starts_the_90_days_again(ctest_t *test) {
    const switches_table none = {.codes = NULL, .count = 0};
    const int64_t back_us = switches_bench_t0 + day_us;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_restart(&none, day_us));
    CHECK(test, switches_bench_restart(&switches_bench_table, back_us));
    CHECK_EQ_U64(test, take_out(back_us + SWITCHES_TAKE_OUT_DAYS * day_us - 1), 0);
    CHECK_EQ_U64(test, take_out(back_us + SWITCHES_TAKE_OUT_DAYS * day_us), 1);
}

static void t_an_absence_of_unknown_length_starts_the_90_days_again(ctest_t *test) {
    const switches_table none = {.codes = NULL, .count = 0};
    const int64_t back_us = switches_bench_t0 + 40 * day_us;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_restart(&none, INT64_MIN));
    CHECK(test, switches_bench_restart(&none, back_us - day_us));
    CHECK(test, switches_bench_restart(&switches_bench_table, back_us));
    CHECK_EQ_U64(test, take_out(back_us + SWITCHES_TAKE_OUT_DAYS * day_us - 1), 0);
    CHECK_EQ_U64(test, take_out(back_us + SWITCHES_TAKE_OUT_DAYS * day_us), 1);
    CHECK(test, switches_bench_restart(&none, back_us + day_us));
    CHECK(test, switches_bench_restart(&switches_bench_table, INT64_MIN));
    CHECK_EQ_U64(test, take_out(INT64_MAX), 0);
}

static void t_an_unknown_time_starts_at_the_next_known_one(ctest_t *test) {
    const switches_table none = {.codes = NULL, .count = 0};
    CHECK(test, switches_bench_open(&none));
    CHECK(test, switches_bench_restart(&switches_bench_table, INT64_MIN));
    CHECK_EQ_U64(test, take_out(INT64_MAX), 0);
    CHECK(test, switches_bench_restart(&switches_bench_table, switches_bench_t0));
    CHECK_EQ_U64(test, take_out(switches_bench_t0 + SWITCHES_TAKE_OUT_DAYS * day_us - 1), 0);
    CHECK_EQ_U64(test, take_out(switches_bench_t0 + SWITCHES_TAKE_OUT_DAYS * day_us), 1);
}

CTEST_SUITE("switches_list",
            {"switches_for_lists_what_is_on_for_this_person_only", t_switches_for_lists_what_is_on_for_this_person_only},
            {"a_switch_fully_on_for_90_days_is_offered", t_a_switch_fully_on_for_90_days_is_offered},
            {"a_break_starts_the_90_days_again", t_a_break_starts_the_90_days_again},
            {"a_break_between_two_starts_starts_the_90_days_again", t_a_break_between_two_starts_starts_the_90_days_again},
            {"the_time_a_switch_is_absent_does_not_count", t_the_time_a_switch_is_absent_does_not_count},
            {"a_clock_that_went_back_gives_no_days", t_a_clock_that_went_back_gives_no_days},
            {"a_clock_of_1970_starts_the_90_days_again", t_a_clock_of_1970_starts_the_90_days_again},
            {"an_absence_of_unknown_length_starts_the_90_days_again", t_an_absence_of_unknown_length_starts_the_90_days_again},
            {"an_unknown_time_starts_at_the_next_known_one", t_an_unknown_time_starts_at_the_next_known_one})
