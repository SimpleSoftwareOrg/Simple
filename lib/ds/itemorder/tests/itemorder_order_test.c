#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/itemorder/itemorder.h"
#include "lib/ds/itemorder/tests/itemorder_kit.h"

enum { WAITING = 100, ROWS_MOST = WAITING + 1 };

static itemorder_row g_rows[ROWS_MOST];
static uint64_t g_numbers[ROWS_MOST];

static itemorder_row row_with_levels(uint64_t number, itemorder_level person, itemorder_level agent) {
    itemorder_row row = itemorder_kit_row(number);
    row.person_level = person;
    row.agent_level = agent;
    return row;
}

static itemorder_row row_with_figures(uint64_t number, uint32_t place, uint32_t frees, uint64_t age_ms) {
    itemorder_row row = itemorder_kit_row(number);
    row.place = place;
    row.frees = frees;
    row.age_ms = age_ms;
    return row;
}

static void expect_order(ctest_t *test, const uint64_t *expected, uint32_t count) {
    CHECK_EQ_U64(test, itemorder_kit_all(g_rows, count, g_numbers), count);
    for (uint32_t index = 0; index < count; index++) CHECK_EQ_U64(test, g_numbers[index], expected[index]);
}

static void t_now_before_high_before_usual_before_later(ctest_t *test) {
    static const uint64_t expected[] = {7, 4, 6, 5, 8, 9};
    g_rows[0] = row_with_levels(9, ITEMORDER_LATER, ITEMORDER_NOW);
    g_rows[1] = itemorder_kit_row(8);
    g_rows[2] = row_with_levels(7, ITEMORDER_NOW, ITEMORDER_LATER);
    g_rows[3] = row_with_levels(6, ITEMORDER_NO_LEVEL, ITEMORDER_HIGH);
    g_rows[4] = row_with_levels(5, ITEMORDER_NO_LEVEL, (itemorder_level)9);
    g_rows[5] = row_with_levels(4, (itemorder_level)9, ITEMORDER_HIGH);
    expect_order(test, expected, 6);
}

static void t_r12_the_word_of_a_person_stands_above_an_agent(ctest_t *test) {
    itemorder_row first = row_with_levels(1, ITEMORDER_LATER, ITEMORDER_NOW);
    itemorder_row second = itemorder_kit_row(2);
    CHECK(test, itemorder_before(&second, &first));
    CHECK(test, !itemorder_before(&first, &second));
    first = row_with_levels(1, ITEMORDER_NOW, ITEMORDER_LATER);
    second = row_with_levels(2, ITEMORDER_NO_LEVEL, ITEMORDER_NOW);
    second.age_ms = 5000;
    CHECK(test, !itemorder_before(&first, &second));
    second.age_ms = first.age_ms;
    CHECK(test, itemorder_before(&first, &second));
}

static void t_the_five_rules_in_their_order(ctest_t *test) {
    static const uint64_t expected[] = {10, 5, 4, 7, 8, 3, 2, 6, 1, 11};
    g_rows[0] = row_with_figures(1, 0, 0, 9000);
    g_rows[1] = row_with_figures(2, 0, 1, 1000);
    g_rows[2] = row_with_figures(3, 0, 3, 1000);
    g_rows[3] = row_with_figures(4, 2, 0, 1000);
    g_rows[4] = row_with_figures(5, 1, 0, 1000);
    g_rows[5] = row_with_figures(6, 0, 0, 9001);
    g_rows[6] = row_with_figures(7, UINT32_MAX, 0, 1000);
    g_rows[7] = row_with_figures(8, 0, UINT32_MAX, UINT64_MAX);
    g_rows[8] = row_with_levels(10, ITEMORDER_HIGH, ITEMORDER_NO_LEVEL);
    g_rows[9] = row_with_figures(11, 0, 0, 0);
    expect_order(test, expected, 10);
}

static void t_what_frees_three_others_comes_before_what_frees_one(ctest_t *test) {
    itemorder_row one = row_with_figures(2, 0, 1, 9000);
    itemorder_row three = row_with_figures(3, 0, 3, 1000);
    CHECK(test, itemorder_before(&three, &one));
    CHECK(test, !itemorder_before(&one, &three));
}

static void fill_waiting(itemorder_reason reason) {
    for (uint32_t index = 0; index < WAITING; index++) {
        g_rows[index] = row_with_levels(index + 1u, ITEMORDER_NOW, ITEMORDER_NO_LEVEL);
        g_rows[index].waits_for_person = reason == ITEMORDER_WAITS_FOR_PERSON;
        g_rows[index].waits_for_item = reason == ITEMORDER_WAITS_FOR_ITEM;
        g_rows[index].folders_held = reason == ITEMORDER_FOLDERS_HELD;
    }
    g_rows[WAITING] = row_with_levels(WAITING + 1, ITEMORDER_LATER, ITEMORDER_NO_LEVEL);
}

static void t_r16_a_waiting_item_holds_nobody_else(ctest_t *test) {
    fill_waiting(ITEMORDER_WAITS_FOR_PERSON);
    CHECK_EQ_U64(test, itemorder_kit_next(g_rows, ROWS_MOST, NULL), WAITING + 1);
    fill_waiting(ITEMORDER_WAITS_FOR_ITEM);
    CHECK_EQ_U64(test, itemorder_kit_next(g_rows, ROWS_MOST, NULL), WAITING + 1);
    fill_waiting(ITEMORDER_FOLDERS_HELD);
    CHECK_EQ_U64(test, itemorder_kit_next(g_rows, ROWS_MOST, NULL), WAITING + 1);
}

static void t_r13_a_new_order_does_not_touch_a_taken_row(ctest_t *test) {
    static itemorder_row copy[2];
    bool taken[2] = {true, false};
    g_rows[0] = itemorder_kit_row(1);
    g_rows[1] = itemorder_kit_row(2);
    CHECK_EQ_U64(test, itemorder_kit_next(g_rows, 2, taken), 2);
    g_rows[0].person_level = ITEMORDER_NOW;
    g_rows[1].person_level = ITEMORDER_LATER;
    memcpy(copy, g_rows, sizeof copy);
    CHECK_EQ_U64(test, itemorder_kit_next(g_rows, 2, taken), 2);
    ctest_raw(copy, sizeof copy);
    ctest_raw(g_rows, sizeof copy);
    CHECK(test, memcmp(copy, g_rows, sizeof copy) == 0);
    CHECK(test, taken[0] && !taken[1]);
    CHECK_EQ_U64(test, itemorder_kit_next(g_rows, 2, NULL), 1);
    taken[1] = true;
    CHECK_EQ_U64(test, itemorder_kit_next(g_rows, 2, taken), 0);
}

static void t_nothing_gives_nothing(ctest_t *test) {
    itemorder_row empty = {0};
    CHECK(test, itemorder_next(NULL, 0, NULL) == NULL);
    CHECK(test, itemorder_early(NULL, 0, 1) == NULL);
    CHECK(test, itemorder_next(&empty, 1, NULL) == NULL);
}

static void t_the_same_number_is_never_before_itself(ctest_t *test) {
    itemorder_row left = itemorder_kit_row(3);
    itemorder_row right = itemorder_kit_row(3);
    CHECK(test, !itemorder_before(&left, &right));
    CHECK(test, !itemorder_before(&right, &left));
}

CTEST_SUITE("itemorder_order",
            {"now_before_high_before_usual_before_later", t_now_before_high_before_usual_before_later},
            {"r12_the_word_of_a_person_stands_above_an_agent", t_r12_the_word_of_a_person_stands_above_an_agent},
            {"the_five_rules_in_their_order", t_the_five_rules_in_their_order},
            {"what_frees_three_others_comes_before_what_frees_one", t_what_frees_three_others_comes_before_what_frees_one},
            {"r16_a_waiting_item_holds_nobody_else", t_r16_a_waiting_item_holds_nobody_else},
            {"r13_a_new_order_does_not_touch_a_taken_row", t_r13_a_new_order_does_not_touch_a_taken_row},
            {"nothing_gives_nothing", t_nothing_gives_nothing},
            {"the_same_number_is_never_before_itself", t_the_same_number_is_never_before_itself})
