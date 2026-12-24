#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/switches/tests/switches_bench.h"

enum { TENTH = 1000, HALF = 5000, WAYS = 5 };

typedef struct way {
    const switches_table *before_off;
    const switches_table *after_off;
    bool has_a_share;
} way;

static const char tea[] = "cheaper_tea";
static const switches_table none = {.codes = NULL, .count = 0};
static const way ways[WAYS] = {
    {.has_a_share = true},
    {.has_a_share = false},
    {.has_a_share = true, .after_off = &switches_bench_table},
    {.has_a_share = true, .after_off = &none},
    {.has_a_share = true, .before_off = &none},
};
static const switches_entry *list[SWITCHES_MOST];
static switches_new fresh[SWITCHES_MOST];
static switches_book before;

static uint32_t present_order(void) {
    const switches_entry *entry = switches_find(switches_bench_book(), core_str_from_cstr(tea));
    return entry != NULL ? entry->order : UINT32_MAX;
}

static switches_answer asked(const switches_set *event) {
    return switches_may_set(switches_bench_book(), event, core_str_from_cstr(tea));
}

static bool restart(const switches_table *table) {
    return table == NULL || switches_bench_restart(table, switches_bench_t0);
}

static bool changes_nothing_but_the_count(const switches_set *event) {
    before = *switches_bench_book();
    before.refused++;
    if (switches_bench_send(event, tea, switches_bench_t0) != EVTEST_OK) return false;
    return memcmp(&before, switches_bench_book(), sizeof before) == 0;
}

static bool turned_off_on(const way *way) {
    if (!restart(way->before_off) || !switches_bench_set(tea, SWITCHES_OFF, 0, 0)) return false;
    return restart(way->after_off);
}

static void t_an_order_to_grow_sent_before_off_changes_nothing(ctest_t *test) {
    for (uint32_t index = 0; index < WAYS; index++) {
        switches_set grow = switches_bench_order(SWITCHES_SHARE, 0, HALF);
        CHECK(test, switches_bench_open(&switches_bench_table));
        CHECK(test, !ways[index].has_a_share || switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
        grow.after_order = present_order();
        CHECK_EQ_I64(test, asked(&grow), SWITCHES_TAKEN);
        CHECK(test, turned_off_on(&ways[index]));
        CHECK(test, changes_nothing_but_the_count(&grow));
        CHECK(test, restart(&switches_bench_table));
        CHECK_EQ_I64(test, asked(&grow), SWITCHES_OUT_OF_DATE);
        CHECK(test, changes_nothing_but_the_count(&grow));
    }
}

static void t_two_people_who_change_at_once_the_second_is_told(ctest_t *test) {
    switches_set first = switches_bench_order(SWITCHES_SHARE, 0, HALF);
    switches_set second = switches_bench_order(SWITCHES_ALL, 0, 0);
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    first.after_order = present_order();
    second.after_order = present_order();
    CHECK_EQ_I64(test, switches_bench_send(&first, tea, switches_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, asked(&second), SWITCHES_OUT_OF_DATE);
    CHECK(test, changes_nothing_but_the_count(&second));
    CHECK_EQ_U64(test, before.entries[0].parts, HALF);
    second.after_order = present_order();
    CHECK_EQ_I64(test, switches_bench_send(&second, tea, switches_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, switches_bench_book()->entries[0].state, SWITCHES_ALL);
}

static void t_off_counts_whatever_it_saw(ctest_t *test) {
    static const uint32_t seen[] = {0, 1, 77, UINT32_MAX};
    CHECK(test, switches_bench_open(&switches_bench_table));
    for (uint32_t index = 0; index < sizeof seen / sizeof seen[0]; index++) {
        switches_set off = switches_bench_order(SWITCHES_OFF, 0, 0);
        off.after_order = seen[index];
        CHECK(test, switches_bench_set(tea, SWITCHES_ALL, 0, 0));
        CHECK_EQ_I64(test, asked(&off), SWITCHES_TAKEN);
        CHECK_EQ_I64(test, switches_bench_send(&off, tea, switches_bench_t0), EVTEST_OK);
        CHECK(test, !switches_bench_on(tea, 1));
        CHECK_EQ_U64(test, present_order(), 2 * index + 2);
    }
    CHECK_EQ_U64(test, switches_bench_book()->refused, 0);
}

static void t_the_readings_give_the_number_of_the_last_order(ctest_t *test) {
    const switches_asker asker = {.customer = SWITCHES_BENCH_PERSON};
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK_EQ_U64(test, present_order(), 0);
    CHECK(test, switches_bench_set("new_till", SWITCHES_ALL, 0, 0));
    CHECK(test, switches_bench_set(tea, SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK_EQ_U64(test, present_order(), 2);
    CHECK_EQ_U64(test, switches_list(switches_bench_book(), list, SWITCHES_MOST), 3);
    CHECK_EQ_U64(test, list[0]->order, 2);
    CHECK_EQ_U64(test, list[1]->order, 1);
    CHECK_EQ_U64(test, switches_for(switches_bench_book(), &asker, fresh, SWITCHES_MOST), 1);
    CHECK_EQ_U64(test, fresh[0].order, 2);
}

static void t_a_number_is_never_given_twice(ctest_t *test) {
    const switches_table others = switches_bench_many(0, SWITCHES_MOST);
    switches_set grow = switches_bench_order(SWITCHES_SHARE, 0, HALF);
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    grow.after_order = present_order();
    CHECK(test, restart(&others) && restart(&switches_bench_table));
    CHECK_EQ_U64(test, switches_bench_book()->dropped, 1);
    CHECK_EQ_U64(test, present_order(), 0);
    CHECK(test, switches_bench_set(tea, SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK_EQ_I64(test, asked(&grow), SWITCHES_OUT_OF_DATE);
}

static void fold_set(uint8_t state, uint32_t after_order, const char *name) {
    const ev_head head = {.time_us = switches_bench_t0};
    core_str_t text = core_str_from_cstr(name);
    switches_set event = switches_bench_order(state, SWITCHES_BENCH_PERSON, TENTH);
    event.after_order = after_order;
    event.name_bytes = (uint16_t)text.len;
    switches_book_on_set(&before, &head, &event, (ev_bytes){.bytes = (const unsigned char *)name, .len = event.name_bytes});
}

static void t_a_full_counter_stands_still(ctest_t *test) {
    const switches_table others = switches_bench_many(0, SWITCHES_MOST);
    const ev_head head = {.time_us = switches_bench_t0};
    const switches_declared all = {.count = SWITCHES_MOST};
    static switches_row rows[SWITCHES_MOST];
    for (uint32_t index = 0; index < SWITCHES_MOST; index++) rows[index] = switches_row_of(&others.codes[index]);
    CHECK(test, switches_bench_open(&switches_bench_table));
    before = *switches_bench_book();
    before.refused = UINT32_MAX;
    before.dropped = UINT32_MAX;
    before.orders = UINT32_MAX;
    fold_set(SWITCHES_ALL, 0, "no_such_switch");
    CHECK_EQ_U64(test, before.refused, UINT32_MAX);
    fold_set(SWITCHES_ALL, 0, tea);
    CHECK_EQ_U64(test, before.entries[0].order, UINT32_MAX);
    fold_set(SWITCHES_SHARE, UINT32_MAX, tea);
    CHECK_EQ_U64(test, before.entries[0].state, SWITCHES_ALL);
    fold_set(SWITCHES_OFF, 0, tea);
    CHECK_EQ_U64(test, before.entries[0].state, SWITCHES_OFF);
    switches_book_on_declared(&before, &head, &all, (ev_bytes){.bytes = (const unsigned char *)rows, .len = sizeof rows});
    CHECK(test, core_str_eq(switches_last_dropped(&before), core_str_from_cstr(tea)));
    CHECK_EQ_U64(test, before.dropped, UINT32_MAX);
}

CTEST_SUITE("switches_order",
            {"an_order_to_grow_sent_before_off_changes_nothing", t_an_order_to_grow_sent_before_off_changes_nothing},
            {"two_people_who_change_at_once_the_second_is_told", t_two_people_who_change_at_once_the_second_is_told},
            {"off_counts_whatever_it_saw", t_off_counts_whatever_it_saw},
            {"the_readings_give_the_number_of_the_last_order", t_the_readings_give_the_number_of_the_last_order},
            {"a_number_is_never_given_twice", t_a_number_is_never_given_twice},
            {"a_full_counter_stands_still", t_a_full_counter_stands_still})
