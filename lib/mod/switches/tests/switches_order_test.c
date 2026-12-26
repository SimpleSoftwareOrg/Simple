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
static switches_book copy;
static uint64_t heard;

static uint64_t present_order(void) {
    const switches_entry *entry = switches_find(switches_bench_book(), core_str_from_cstr(tea));
    return entry != NULL ? entry->order : 0;
}

static uint64_t next_number(void) {
    return evtest_next_seq(&switches_bench_kit()->bench);
}

static uint64_t declared_at(void) {
    const switches_entry *sign = switches_find(switches_bench_book(), core_str_from_cstr("door_sign"));
    return sign != NULL ? sign->order : 0;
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
    static const uint64_t seen[] = {0, 1, 77, UINT64_MAX};
    CHECK(test, switches_bench_open(&switches_bench_table));
    for (uint32_t index = 0; index < sizeof seen / sizeof seen[0]; index++) {
        switches_set off = switches_bench_order(SWITCHES_OFF, 0, 0);
        uint64_t number;
        off.after_order = seen[index];
        CHECK(test, switches_bench_set(tea, SWITCHES_ALL, 0, 0));
        CHECK_EQ_I64(test, asked(&off), SWITCHES_TAKEN);
        number = next_number();
        CHECK_EQ_I64(test, switches_bench_send(&off, tea, switches_bench_t0), EVTEST_OK);
        CHECK(test, !switches_bench_on(tea, 1));
        CHECK_EQ_U64(test, present_order(), number);
    }
    CHECK_EQ_U64(test, switches_bench_book()->refused, 0);
}

static void t_the_readings_give_the_number_of_the_last_order(ctest_t *test) {
    const switches_asker asker = {.customer = SWITCHES_BENCH_PERSON};
    uint64_t number;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK_EQ_U64(test, present_order(), declared_at());
    CHECK(test, present_order() != 0);
    number = next_number();
    CHECK(test, switches_bench_set(tea, SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK_EQ_U64(test, switches_list(switches_bench_book(), list, SWITCHES_MOST), 3);
    CHECK_EQ_U64(test, list[0]->order, number);
    CHECK_EQ_U64(test, list[1]->order, declared_at());
    CHECK_EQ_U64(test, switches_for(switches_bench_book(), &asker, fresh, SWITCHES_MOST), 1);
    CHECK_EQ_U64(test, fresh[0].order, number);
}

static void t_a_number_that_was_not_the_last_is_refused(ctest_t *test) {
    switches_set grow = switches_bench_order(SWITCHES_SHARE, 0, HALF);
    uint64_t present;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    present = present_order();
    grow.after_order = present + 1;
    CHECK(test, changes_nothing_but_the_count(&grow));
    grow.after_order = UINT64_MAX;
    CHECK(test, changes_nothing_but_the_count(&grow));
    grow.after_order = present - 1;
    CHECK(test, changes_nothing_but_the_count(&grow));
    grow.after_order = present + (UINT64_C(1) << 32);
    CHECK(test, changes_nothing_but_the_count(&grow));
    grow.after_order = present;
    CHECK_EQ_I64(test, asked(&grow), SWITCHES_TAKEN);
}

static void late_after_a_drop(ctest_t *test, bool has_a_share) {
    const switches_table others = switches_bench_many(0, SWITCHES_MOST);
    switches_set grow = switches_bench_order(SWITCHES_SHARE, 0, HALF);
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, !has_a_share || switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH));
    grow.after_order = present_order();
    CHECK(test, switches_bench_set(tea, SWITCHES_OFF, 0, 0));
    CHECK(test, restart(&others) && restart(&switches_bench_table));
    CHECK_EQ_U64(test, switches_bench_book()->dropped, 1);
    CHECK_EQ_U64(test, present_order(), declared_at());
    CHECK(test, changes_nothing_but_the_count(&grow));
    grow.after_order = 0;
    CHECK(test, changes_nothing_but_the_count(&grow));
}

static void t_an_order_that_saw_no_set_is_refused_after_a_drop(ctest_t *test) {
    late_after_a_drop(test, false);
}

static void t_an_order_that_saw_a_set_is_refused_after_a_drop(ctest_t *test) {
    late_after_a_drop(test, true);
}

static void hear_start(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    switches_declared event;
    if (!evtest_output(&switches_bench_kit()->bench, 0, &head, &payload)) return;
    memcpy(&event, payload, sizeof event);
    head = (ev_head){.len = head.len, .seq = ++heard, .cause = head.seq, .time_us = switches_bench_t0};
    head = switches_routed_head(&head);
    switches_book_on_declared(&copy, &head, &event, (ev_bytes){.bytes = payload + sizeof event, .len = head.len - SWITCHES_DECLARED_BYTES});
}

static bool send_to_both(const switches_set *event) {
    ev_head head = {.seq = ++heard, .cause = next_number(), .time_us = switches_bench_t0};
    switches_set named = *event;
    named.name_bytes = sizeof tea - 1;
    if (switches_bench_send(event, tea, switches_bench_t0) != EVTEST_OK) return false;
    head = switches_routed_head(&head);
    switches_book_on_set(&copy, &head, &named, (ev_bytes){.bytes = (const unsigned char *)tea, .len = named.name_bytes});
    return true;
}

static bool set_both(uint8_t state, uint32_t value) {
    switches_set event = switches_bench_order(state, SWITCHES_BENCH_PERSON, value);
    event.after_order = present_order();
    return send_to_both(&event);
}

static bool same_books(void) {
    return memcmp(&copy, switches_bench_book(), sizeof copy) == 0;
}

static void t_a_copy_from_the_start_is_the_same_book(ctest_t *test) {
    memset(&copy, 0, sizeof copy);
    heard = 1000;
    CHECK(test, switches_bench_open(&switches_bench_table));
    hear_start();
    CHECK(test, same_books());
    CHECK(test, set_both(SWITCHES_SHARE, TENTH) && set_both(SWITCHES_SHARE, HALF));
    CHECK(test, same_books());
    CHECK_EQ_U64(test, copy.entries[0].parts, HALF);
    CHECK(test, restart(&none));
    hear_start();
    CHECK(test, set_both(SWITCHES_OFF, 0));
    CHECK(test, same_books());
}

static void t_a_late_order_is_refused_in_a_book_linked_later(ctest_t *test) {
    switches_set grow = switches_bench_order(SWITCHES_SHARE, 0, HALF);
    memset(&copy, 0, sizeof copy);
    heard = 0;
    CHECK(test, switches_bench_open(&switches_bench_table));
    grow.after_order = present_order();
    CHECK(test, switches_bench_set(tea, SWITCHES_SHARE, 0, TENTH) && switches_bench_set(tea, SWITCHES_OFF, 0, 0));
    CHECK(test, restart(&switches_bench_table));
    hear_start();
    CHECK(test, send_to_both(&grow));
    CHECK_EQ_U64(test, copy.entries[0].state, SWITCHES_NEVER_SET);
    CHECK_EQ_U64(test, copy.refused, 1);
}

static void t_a_book_linked_later_agrees_again_after_off(ctest_t *test) {
    memset(&copy, 0, sizeof copy);
    heard = 0;
    CHECK(test, switches_bench_open(&switches_bench_table) && restart(&switches_bench_table));
    hear_start();
    CHECK(test, set_both(SWITCHES_SHARE, TENTH));
    CHECK_EQ_U64(test, switches_bench_book()->entries[0].parts, TENTH);
    CHECK_EQ_U64(test, copy.entries[0].state, SWITCHES_NEVER_SET);
    CHECK(test, set_both(SWITCHES_OFF, 0) && set_both(SWITCHES_SHARE, HALF));
    CHECK_EQ_U64(test, copy.entries[0].parts, HALF);
    CHECK_EQ_U64(test, copy.entries[0].order, present_order());
}

static bool fold_set(uint64_t number, uint8_t state) {
    const ev_head head = {.time_us = switches_bench_t0, .seq = number};
    switches_set event = switches_bench_order(state, SWITCHES_BENCH_PERSON, TENTH);
    uint32_t refused = before.refused;
    event.name_bytes = sizeof tea - 1;
    event.after_order = before.entries[0].order;
    switches_book_on_set(&before, &head, &event, (ev_bytes){.bytes = (const unsigned char *)tea, .len = event.name_bytes});
    return before.refused == refused;
}

static void t_0_is_taken_from_nobody_but_off(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    before = *switches_bench_book();
    before.entries[0].order = 0;
    CHECK(test, !fold_set(1, SWITCHES_ALL));
    CHECK(test, fold_set(2, SWITCHES_OFF));
    CHECK(test, fold_set(3, SWITCHES_ALL));
}

static void t_a_full_counter_stands_still(ctest_t *test) {
    const switches_table others = switches_bench_many(0, SWITCHES_MOST);
    const ev_head head = {.time_us = switches_bench_t0, .seq = 9};
    const switches_declared all = {.count = SWITCHES_MOST};
    static switches_row rows[SWITCHES_MOST];
    for (uint32_t index = 0; index < SWITCHES_MOST; index++) rows[index] = switches_row_of(&others.codes[index]);
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set(tea, SWITCHES_OFF, 0, 0) && switches_bench_set("new_till", SWITCHES_ALL, 0, 0));
    before = *switches_bench_book();
    before.refused = UINT32_MAX;
    before.dropped = UINT32_MAX;
    before.finished = UINT32_MAX;
    before.entries[0].order = 0;
    CHECK(test, fold_set(8, SWITCHES_ALL));
    CHECK_EQ_U64(test, before.entries[0].state, SWITCHES_OFF);
    CHECK_EQ_U64(test, before.refused, UINT32_MAX);
    switches_book_on_declared(&before, &head, &all, (ev_bytes){.bytes = (const unsigned char *)rows, .len = sizeof rows});
    CHECK_EQ_U64(test, before.dropped, UINT32_MAX);
    CHECK_EQ_U64(test, before.finished, UINT32_MAX);
}

CTEST_SUITE("switches_order",
            {"an_order_to_grow_sent_before_off_changes_nothing", t_an_order_to_grow_sent_before_off_changes_nothing},
            {"two_people_who_change_at_once_the_second_is_told", t_two_people_who_change_at_once_the_second_is_told},
            {"off_counts_whatever_it_saw", t_off_counts_whatever_it_saw},
            {"the_readings_give_the_number_of_the_last_order", t_the_readings_give_the_number_of_the_last_order},
            {"a_number_that_was_not_the_last_is_refused", t_a_number_that_was_not_the_last_is_refused},
            {"an_order_that_saw_no_set_is_refused_after_a_drop", t_an_order_that_saw_no_set_is_refused_after_a_drop},
            {"an_order_that_saw_a_set_is_refused_after_a_drop", t_an_order_that_saw_a_set_is_refused_after_a_drop},
            {"a_copy_from_the_start_is_the_same_book", t_a_copy_from_the_start_is_the_same_book},
            {"a_late_order_is_refused_in_a_book_linked_later", t_a_late_order_is_refused_in_a_book_linked_later},
            {"a_book_linked_later_agrees_again_after_off", t_a_book_linked_later_agrees_again_after_off},
            {"0_is_taken_from_nobody_but_off", t_0_is_taken_from_nobody_but_off},
            {"a_full_counter_stands_still", t_a_full_counter_stands_still})
