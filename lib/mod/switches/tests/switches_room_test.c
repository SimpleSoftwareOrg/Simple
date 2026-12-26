#include "ctest/ctest.h"
#include "lib/mod/switches/tests/switches_bench.h"

enum { FINISHED = 128, KINDS = 6, LOST = 10, HOME = 826, TENTH = 1000 };

static const int64_t day_us = 86400000000;
static const switches_table none = {.codes = NULL, .count = 0};
static const uint8_t leave_in_this_order[KINDS] = {SWITCHES_NEVER_SET, SWITCHES_ALL, SWITCHES_SHARE, SWITCHES_ONE_PROPERTY,
                                                   SWITCHES_ONE_PERSON, SWITCHES_OFF};
static core_str_t names[SWITCHES_DROPPED_NAMES + 1];

static bool restart(const switches_table *table) {
    return switches_bench_restart(table, switches_bench_t0);
}

static bool set_from(const switches_table *table, uint32_t first, uint8_t state) {
    bool all_taken = true;
    for (uint32_t index = first; index < table->count; index++) {
        all_taken = all_taken && switches_bench_set(table->codes[index].name, state, SWITCHES_BENCH_PERSON, TENTH);
    }
    return all_taken;
}

static bool has(const char *name) {
    return switches_find(switches_bench_book(), core_str_from_cstr(name)) != NULL;
}

static void t_128_finished_features_leave_room_and_no_off_is_lost(ctest_t *test) {
    const switches_table first = switches_bench_many(0, SWITCHES_MOST);
    const switches_table second = switches_bench_many(1, SWITCHES_MOST - 1);
    const switches_table third = {.codes = first.codes + 1, .count = SWITCHES_MOST - 1};
    CHECK(test, switches_bench_open(&first));
    CHECK(test, switches_bench_set("s0_0", SWITCHES_OFF, 0, 0) && set_from(&first, 1, SWITCHES_ALL));
    CHECK(test, restart(&second));
    CHECK(test, switches_bench_set("s1_0", SWITCHES_ALL, 0, 0));
    CHECK(test, restart(&third));
    CHECK_EQ_U64(test, switches_bench_book()->finished, FINISHED);
    CHECK_EQ_U64(test, switches_bench_book()->dropped, 0);
    CHECK_EQ_U64(test, switches_bench_book()->refused, 0);
    CHECK(test, restart(&first));
    CHECK(test, has("s0_0") && !switches_bench_on("s0_0", 1));
    CHECK_EQ_U64(test, switches_find(switches_bench_book(), core_str_from_cstr("s0_0"))->state, SWITCHES_OFF);
}

static bool set_the_kinds(const switches_table *first) {
    bool all_taken = set_from(first, KINDS, SWITCHES_OFF);
    for (uint32_t index = 1; index < KINDS; index++) {
        uint8_t state = leave_in_this_order[KINDS - index];
        all_taken = all_taken && switches_bench_set(first->codes[index].name, state, SWITCHES_BENCH_PERSON, HOME);
    }
    return all_taken;
}

static void t_what_would_be_missed_most_goes_last(ctest_t *test) {
    static const char *const left[KINDS] = {"s0_0", "s0_5", "s0_4", "s0_3", "s0_2", "s0_1"};
    const switches_table first = switches_bench_many(0, SWITCHES_MOST);
    CHECK(test, switches_bench_open(&first));
    CHECK(test, set_the_kinds(&first));
    for (uint16_t count = 1; count <= KINDS; count++) {
        const switches_table others = switches_bench_many(1, count);
        CHECK(test, has(left[count - 1]));
        CHECK(test, restart(&others));
        CHECK(test, !has(left[count - 1]));
    }
    CHECK_EQ_U64(test, switches_bench_book()->finished, 1);
    CHECK_EQ_U64(test, switches_bench_book()->dropped, 4);
}

static void t_a_finished_feature_goes_after_400_days(ctest_t *test) {
    const int64_t end_us = switches_bench_t0 + SWITCHES_ABSENT_DAYS * day_us;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_ALL, 0, 0));
    CHECK(test, switches_bench_set("new_till", SWITCHES_SHARE, 0, TENTH));
    CHECK(test, switches_bench_set("door_sign", SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK(test, restart(&none));
    CHECK(test, switches_bench_restart(&none, end_us - 1) && has("cheaper_tea"));
    CHECK(test, switches_bench_restart(&none, end_us) && !has("cheaper_tea"));
    CHECK_EQ_U64(test, switches_bench_book()->count, 2);
    CHECK_EQ_U64(test, switches_bench_book()->finished, 1);
    CHECK_EQ_U64(test, switches_last_dropped(switches_bench_book(), names, SWITCHES_DROPPED_NAMES), 0);
}

static void t_the_last_8_lost_settings_are_named(ctest_t *test) {
    const switches_table first = switches_bench_many(0, SWITCHES_MOST);
    const switches_table others = switches_bench_many(1, LOST);
    CHECK(test, switches_bench_open(&first));
    CHECK(test, set_from(&first, 0, SWITCHES_OFF));
    CHECK(test, restart(&others));
    CHECK_EQ_U64(test, switches_bench_book()->dropped, LOST);
    CHECK_EQ_U64(test, switches_last_dropped(switches_bench_book(), names, SWITCHES_DROPPED_NAMES + 1), SWITCHES_DROPPED_NAMES);
    CHECK(test, core_str_eq(names[0], core_str_from_cstr("s0_9")));
    CHECK(test, core_str_eq(names[1], core_str_from_cstr("s0_8")));
    CHECK(test, core_str_eq(names[SWITCHES_DROPPED_NAMES - 1], core_str_from_cstr("s0_2")));
    CHECK_EQ_U64(test, switches_last_dropped(switches_bench_book(), names, 3), 3);
}

CTEST_SUITE("switches_room",
            {"128_finished_features_leave_room_and_no_off_is_lost", t_128_finished_features_leave_room_and_no_off_is_lost},
            {"what_would_be_missed_most_goes_last", t_what_would_be_missed_most_goes_last},
            {"a_finished_feature_goes_after_400_days", t_a_finished_feature_goes_after_400_days},
            {"the_last_8_lost_settings_are_named", t_the_last_8_lost_settings_are_named})
