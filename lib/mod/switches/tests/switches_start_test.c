#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/switches/tests/switches_bench.h"

enum { NAME_BYTES = 8 };

static char names[2][SWITCHES_MOST + 1][NAME_BYTES];
static switches_code many[2][SWITCHES_MOST + 1];

static switches_table many_codes(uint32_t set, uint16_t count) {
    for (uint32_t index = 0; index <= SWITCHES_MOST; index++) {
        (void)snprintf(names[set][index], NAME_BYTES, "s%u_%u", (unsigned)(set % 2u), (unsigned)(index % 1000u));
        many[set][index] = (switches_code){names[set][index], "One of many.", false};
    }
    return (switches_table){.codes = many[set], .count = count};
}

static void t_the_table_is_declared_once_at_each_start(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    switches_declared declared;
    switches_row row;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK_EQ_U64(test, evtest_output_count(&switches_bench_kit()->bench), 1);
    CHECK(test, evtest_output(&switches_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, SWITCHES_SHOP_DECLARED);
    CHECK_EQ_U64(test, head.len, sizeof declared + 3 * sizeof row);
    memcpy(&declared, payload, sizeof declared);
    memcpy(&row, payload + sizeof declared + 2 * sizeof row, sizeof row);
    CHECK_EQ_U64(test, declared.count, 3);
    CHECK_EQ_U64(test, row.starts, SWITCHES_STARTS_ON);
    CHECK(test, row.name_bytes == 9 && memcmp(row.name, "door_sign", 10) == 0);
    CHECK(test, row.about_bytes == 31 && memcmp(row.about, "The sign at the door says open.", 32) == 0);
    CHECK_EQ_U64(test, switches_bench_book()->count, 3);
}

static void t_after_a_restart_every_switch_stands_as_before(ctest_t *test) {
    static switches_book before;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK(test, switches_bench_set("door_sign", SWITCHES_OFF, 0, 0));
    before = *switches_bench_book();
    CHECK(test, switches_bench_restart(&switches_bench_table, switches_bench_t0 + 1));
    CHECK_EQ_I64(test, memcmp(&before, switches_bench_book(), sizeof before), 0);
    CHECK_EQ_U64(test, before.entries[0].question, SWITCHES_BENCH_QUESTION);
    CHECK_EQ_U64(test, before.entries[0].set_by, SWITCHES_BENCH_SETTER);
    CHECK_EQ_I64(test, before.entries[0].set_us, switches_bench_t0);
}

static void t_a_switch_that_left_the_code_comes_back_as_declared(ctest_t *test) {
    static const switches_code rest[] = {{"door_sign", "Another sentence.", false}};
    const switches_table less = {.codes = rest, .count = 1};
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_ALL, 0, 0));
    CHECK(test, switches_bench_restart(&less, switches_bench_t0));
    CHECK_EQ_U64(test, switches_bench_book()->count, 1);
    CHECK(test, !switches_bench_on("cheaper_tea", 1));
    CHECK(test, !switches_bench_set("cheaper_tea", SWITCHES_ALL, 0, 0));
    CHECK(test, !switches_bench_on("door_sign", 1));
    CHECK_EQ_U64(test, switches_bench_book()->entries[0].row.about_bytes, 17);
    CHECK(test, switches_bench_restart(&switches_bench_table, switches_bench_t0));
    CHECK(test, !switches_bench_on("cheaper_tea", 1));
    CHECK(test, switches_bench_on("door_sign", 1));
}

static void t_an_empty_table_leaves_no_switch(ctest_t *test) {
    const switches_table none = {.codes = NULL, .count = 0};
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_restart(&none, switches_bench_t0));
    CHECK_EQ_U64(test, switches_bench_book()->count, 0);
}

static void t_a_full_table_can_be_exchanged_for_another_full_one(ctest_t *test) {
    const switches_table first = many_codes(0, SWITCHES_MOST);
    const switches_table second = many_codes(1, SWITCHES_MOST);
    CHECK(test, switches_bench_open(&first));
    CHECK_EQ_U64(test, switches_bench_book()->count, SWITCHES_MOST);
    CHECK(test, switches_bench_set("s0_127", SWITCHES_ALL, 0, 0));
    CHECK(test, switches_bench_on("s0_127", 1));
    CHECK(test, switches_bench_restart(&second, switches_bench_t0));
    CHECK_EQ_U64(test, switches_bench_book()->count, SWITCHES_MOST);
    CHECK(test, switches_find(switches_bench_book(), core_str_from_cstr("s1_127")) != NULL);
    CHECK(test, switches_find(switches_bench_book(), core_str_from_cstr("s0_0")) == NULL);
}

static void t_a_table_with_a_mistake_is_not_declared(ctest_t *test) {
    const switches_table over = many_codes(0, SWITCHES_MOST + 1);
    CHECK(test, switches_bench_open(&over));
    CHECK_EQ_U64(test, evtest_output_count(&switches_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, switches_bench_book()->count, 0);
}

static void expect_refused(ctest_t *test, const switches_set *event, const char *name, switches_answer why) {
    static switches_book before;
    before = *switches_bench_book();
    CHECK_EQ_I64(test, switches_may_set(&before, event, core_str_from_cstr(name)), why);
    CHECK_EQ_I64(test, switches_bench_set_with(event, name, switches_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, switches_bench_book()->refused, before.refused + 1);
    before.refused++;
    CHECK_EQ_I64(test, memcmp(&before, switches_bench_book(), sizeof before), 0);
}

static void t_an_unknown_name_is_refused(ctest_t *test) {
    const switches_set all = switches_bench_order(SWITCHES_ALL, 0, 0);
    CHECK(test, switches_bench_open(&switches_bench_table));
    expect_refused(test, &all, "cheaper_te", SWITCHES_UNKNOWN_NAME);
    expect_refused(test, &all, "cheaper_teas", SWITCHES_UNKNOWN_NAME);
    expect_refused(test, &all, "Cheaper_tea", SWITCHES_UNKNOWN_NAME);
    CHECK_EQ_I64(test, switches_may_set(switches_bench_book(), &all, core_str_from_cstr("cheaper_tea")), SWITCHES_TAKEN);
}

static void t_a_set_that_says_nothing_is_refused(ctest_t *test) {
    const switches_set nobody = switches_bench_order(SWITCHES_ONE_PERSON, 0, 0);
    const switches_set no_country = switches_bench_order(SWITCHES_ONE_PROPERTY, 0, 0);
    const switches_set no_share = switches_bench_order(SWITCHES_SHARE, 0, 0);
    const switches_set too_much = switches_bench_order(SWITCHES_SHARE, 0, RELROUTE_WHOLE + 1);
    const switches_set newer = switches_bench_order(SWITCHES_ALL + 1, 0, 0);
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_SHARE, 0, RELROUTE_WHOLE));
    expect_refused(test, &nobody, "cheaper_tea", SWITCHES_WITHOUT_PERSON);
    expect_refused(test, &no_country, "cheaper_tea", SWITCHES_WITHOUT_VALUE);
    expect_refused(test, &no_share, "cheaper_tea", SWITCHES_BAD_SHARE);
    expect_refused(test, &too_much, "cheaper_tea", SWITCHES_BAD_SHARE);
    CHECK_EQ_I64(test, switches_may_set(switches_bench_book(), &newer, core_str_from_cstr("cheaper_tea")), SWITCHES_UNKNOWN_STATE);
}

CTEST_SUITE("switches_start",
            {"the_table_is_declared_once_at_each_start", t_the_table_is_declared_once_at_each_start},
            {"after_a_restart_every_switch_stands_as_before", t_after_a_restart_every_switch_stands_as_before},
            {"a_switch_that_left_the_code_comes_back_as_declared", t_a_switch_that_left_the_code_comes_back_as_declared},
            {"an_empty_table_leaves_no_switch", t_an_empty_table_leaves_no_switch},
            {"a_full_table_can_be_exchanged_for_another_full_one", t_a_full_table_can_be_exchanged_for_another_full_one},
            {"a_table_with_a_mistake_is_not_declared", t_a_table_with_a_mistake_is_not_declared},
            {"an_unknown_name_is_refused", t_an_unknown_name_is_refused},
            {"a_set_that_says_nothing_is_refused", t_a_set_that_says_nothing_is_refused})
