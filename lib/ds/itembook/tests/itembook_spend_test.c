#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { STEP = 101, UNKNOWN = 99 };

static const uint64_t ones = UINT64_MAX;

static void refused(ctest_t *test, itembook_rc answer, itembook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, itembook_kit_unchanged());
}

static itembook_rc end_tokens(const itembook *book, uint64_t item, uint64_t step, uint64_t tokens) {
    itembook_end fact = {.item = {.seq = item}, .step = {.seq = step}, .tokens = tokens, .money = ones, .seconds = UINT32_MAX};
    return itembook_step_ended(book, &fact);
}

static void open_tree(void) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    (void)itembook_kit_open(2, 1);
    (void)itembook_kit_open(3, 2);
    (void)itembook_kit_open(4, 0);
}

static void t_r14_at_the_limit_nothing_new_starts(ctest_t *test) {
    const itembook *book = itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    CHECK_EQ_U64(test, itembook_kit_limit(1, 1000, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_start(1, STEP), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_start(1, STEP + 1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, end_tokens(book, 1, STEP, 999), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_left(1).tokens, 1);
    CHECK_EQ_U64(test, itembook_kit_spend(1, STEP + 2, 1, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_left(1).tokens, 0);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_TOKENS);
    itembook_kit_remember();
    refused(test, itembook_kit_start(1, STEP + 3), ITEMBOOK_IS_STUCK);
    CHECK_EQ_U64(test, itembook_kit_state_steps(), 1);
    CHECK_EQ_U64(test, end_tokens(book, 1, STEP + 1, 50), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_row(1)->used.tokens, 1050);
    CHECK_EQ_U64(test, itembook_kit_left(1).tokens, 0);
    CHECK_EQ_U64(test, itembook_kit_limit(1, 1051, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_left(1).tokens, 1);
    CHECK_EQ_U64(test, itembook_kit_start(1, STEP + 3), ITEMBOOK_APPLIED);
}

static void t_minutes_are_counted_in_seconds(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    CHECK_EQ_U64(test, itembook_kit_limit(1, ones, 2), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_spend(1, STEP, 0, 61), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_left(1).minutes, 1);
    CHECK_EQ_U64(test, itembook_kit_spend(1, STEP + 1, 0, 58), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_left(1).minutes, 1);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_spend(1, STEP + 2, 0, 1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_left(1).minutes, 0);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_MINUTES);
}

static void t_without_a_limit_nothing_ends(ctest_t *test) {
    itembook_room left;
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    left = itembook_kit_left(1);
    CHECK_EQ_U64(test, left.tokens, ones);
    CHECK_EQ_U64(test, left.money, ones);
    CHECK_EQ_U64(test, left.minutes, UINT32_MAX);
    CHECK_EQ_U64(test, itembook_kit_spend(1, STEP, UINT64_C(5000000000), 0), ITEMBOOK_APPLIED);
    left = itembook_kit_left(1);
    CHECK_EQ_U64(test, left.tokens, ones);
    CHECK_EQ_U64(test, left.money, ones);
    CHECK_EQ_U64(test, left.minutes, UINT32_MAX);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
}

static void end_money(ctest_t *test, const itembook *book, uint64_t step, uint64_t money) {
    itembook_end fact = {.item = {.seq = 1}, .step = {.seq = step}, .tokens = ones, .money = money, .seconds = UINT32_MAX};
    CHECK_EQ_U64(test, itembook_kit_start(1, step), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_step_ended(book, &fact), ITEMBOOK_APPLIED);
}

static void t_not_known_is_not_nothing(ctest_t *test) {
    const itembook *book = itembook_kit_begin(KIT_FEW);
    const itembook_row *row;
    (void)itembook_kit_open(1, 0);
    end_money(test, book, STEP, ones);
    row = itembook_kit_row(1);
    CHECK_EQ_U64(test, row->used.tokens, 0);
    CHECK_EQ_U64(test, row->used.money, ones);
    CHECK_EQ_U64(test, row->used.seconds, 0);
    end_money(test, book, STEP + 1, 0);
    CHECK_EQ_U64(test, itembook_kit_row(1)->used.money, 0);
    end_money(test, book, STEP + 2, 30);
    CHECK_EQ_U64(test, itembook_kit_row(1)->used.money, 30);
    end_money(test, book, STEP + 3, ones);
    CHECK_EQ_U64(test, itembook_kit_row(1)->used.money, 30);
}

static void t_money_stops_nothing(ctest_t *test) {
    const itembook *book = itembook_kit_begin(KIT_FEW);
    itembook_limit limit = {.item = {.seq = 1}, .tokens = ones, .money = 10, .minutes = UINT32_MAX};
    (void)itembook_kit_open(1, 0);
    CHECK_EQ_U64(test, itembook_limited(book, &limit), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_left(1).money, ones);
    end_money(test, book, STEP, 25);
    CHECK_EQ_U64(test, itembook_kit_left(1).money, 0);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_start(1, STEP + 1), ITEMBOOK_APPLIED);
}

static void check_tokens_root(ctest_t *test) {
    CHECK_EQ_U64(test, itembook_kit_limit(1, 100, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_spend(3, STEP, 60, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_left(1).tokens, 40);
    CHECK_EQ_U64(test, itembook_kit_left(2).tokens, 40);
    CHECK_EQ_U64(test, itembook_kit_left(3).tokens, 40);
    CHECK_EQ_U64(test, itembook_kit_row(2)->used.tokens, 0);
    CHECK_EQ_U64(test, itembook_kit_spend(2, STEP + 1, 40, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_may_start(2), ITEMBOOK_ROOT_EMPTY);
    CHECK_EQ_U64(test, itembook_kit_may_start(3), ITEMBOOK_ROOT_EMPTY);
    CHECK_EQ_U64(test, itembook_kit_may_start(1), ITEMBOOK_IS_STUCK);
    CHECK_EQ_U64(test, itembook_kit_may_start(4), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_TOKENS);
    CHECK_EQ_U64(test, itembook_kit_asks(2), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_asks(3), ITEMBOOK_ASKS_NOTHING);
}

static void t_an_empty_root_holds_all_its_children(ctest_t *test) {
    open_tree();
    CHECK_EQ_U64(test, itembook_kit_start(3, STEP + 50), ITEMBOOK_APPLIED);
    check_tokens_root(test);
    itembook_kit_remember();
    refused(test, itembook_kit_start(3, STEP + 51), ITEMBOOK_ROOT_EMPTY);
    CHECK_EQ_U64(test, itembook_kit_end(3, STEP + 50, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_row(3)->tries.work, 1);
    CHECK_EQ_U64(test, itembook_kit_limit(1, ones, 1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_spend(3, STEP + 2, 0, 60), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_may_start(2), ITEMBOOK_ROOT_EMPTY);
    CHECK_EQ_U64(test, itembook_kit_may_start(1), ITEMBOOK_IS_STUCK);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_MINUTES);
}

static void t_only_the_root_asks_when_it_is_empty(ctest_t *test) {
    open_tree();
    CHECK_EQ_U64(test, itembook_kit_limit(1, 100, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_limit(2, 30, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_spend(2, STEP, 100, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_TOKENS);
    CHECK_EQ_U64(test, itembook_kit_asks(2), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_may_start(1), ITEMBOOK_IS_STUCK);
    CHECK_EQ_U64(test, itembook_kit_may_start(2), ITEMBOOK_ROOT_EMPTY);
    CHECK_EQ_U64(test, itembook_kit_limit(1, 200, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_asks(2), ITEMBOOK_ASKS_TOKENS);
    CHECK_EQ_U64(test, itembook_kit_may_start(1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_may_start(2), ITEMBOOK_IS_STUCK);
    CHECK_EQ_U64(test, itembook_kit_limit(2, 150, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(2), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_left(2).tokens, 50);
    CHECK_EQ_U64(test, itembook_kit_start(2, STEP + 1), ITEMBOOK_APPLIED);
}

static void t_an_answer_counts_while_the_root_is_empty(ctest_t *test) {
    open_tree();
    CHECK_EQ_U64(test, itembook_kit_limit(1, 100, UINT32_MAX), ITEMBOOK_APPLIED);
    for (uint64_t offset = 0; offset < 3; offset++) {
        CHECK_EQ_U64(test, itembook_kit_start(2, STEP + offset), ITEMBOOK_APPLIED);
        CHECK_EQ_U64(test, itembook_kit_end(2, STEP + offset, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_APPLIED);
    }
    CHECK_EQ_U64(test, itembook_kit_asks(2), ITEMBOOK_ASKS_WORK_FAULTS);
    CHECK_EQ_U64(test, itembook_kit_spend(3, STEP + 3, 100, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_TOKENS);
    CHECK_EQ_U64(test, itembook_kit_asks(2), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_go_on(2), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_kit_go_on(2), ITEMBOOK_NOTHING_TO_ASK);
    CHECK_EQ_U64(test, itembook_kit_limit(1, 200, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(2), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_left(2).work_tries, ITEMBOOK_WORK_TRIES);
    CHECK_EQ_U64(test, itembook_kit_start(2, STEP + 4), ITEMBOOK_APPLIED);
}

static void t_a_child_has_its_own_limit_too(ctest_t *test) {
    open_tree();
    (void)itembook_kit_open(5, 1);
    CHECK_EQ_U64(test, itembook_kit_limit(1, 100, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_limit(2, 30, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_spend(2, STEP, 30, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(2), ITEMBOOK_ASKS_TOKENS);
    CHECK_EQ_U64(test, itembook_kit_left(2).tokens, 0);
    CHECK_EQ_U64(test, itembook_kit_left(1).tokens, 70);
    CHECK_EQ_U64(test, itembook_kit_start(5, STEP + 1), ITEMBOOK_APPLIED);
    open_tree();
    CHECK_EQ_U64(test, itembook_kit_limit(1, 100, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_limit(2, 30, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_spend(1, STEP, 90, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_left(2).tokens, 10);
}

static void t_a_middle_item_holds_nobody_below_it(ctest_t *test) {
    open_tree();
    CHECK_EQ_U64(test, itembook_kit_limit(2, 10, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_spend(2, STEP, 10, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_may_start(2), ITEMBOOK_IS_STUCK);
    CHECK_EQ_U64(test, itembook_kit_start(3, STEP + 1), ITEMBOOK_APPLIED);
}

static void t_a_limit_of_nothing_asks_at_once(ctest_t *test) {
    open_tree();
    CHECK_EQ_U64(test, itembook_kit_limit(1, 0, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_limit(4, ones, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_TOKENS);
    CHECK_EQ_U64(test, itembook_kit_asks(4), ITEMBOOK_ASKS_MINUTES);
    CHECK_EQ_U64(test, itembook_kit_may_start(1), ITEMBOOK_IS_STUCK);
    CHECK_EQ_U64(test, itembook_kit_may_start(4), ITEMBOOK_IS_STUCK);
}

static void t_a_sum_never_turns_over(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    CHECK_EQ_U64(test, itembook_kit_limit(1, ones - 1u, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_spend(1, STEP, ones - 2u, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_left(1).tokens, 1);
    CHECK_EQ_U64(test, itembook_kit_spend(1, STEP + 1, 5, 0), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_row(1)->used.tokens, ones - 1u);
    CHECK_EQ_U64(test, itembook_kit_left(1).tokens, 0);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_TOKENS);
}

static void t_tries_are_asked_before_the_limit(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    CHECK_EQ_U64(test, itembook_kit_limit(1, 0, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_limit(1, 100, UINT32_MAX), ITEMBOOK_APPLIED);
    for (uint64_t offset = 0; offset < 3; offset++) {
        CHECK_EQ_U64(test, itembook_kit_start(1, STEP + offset), ITEMBOOK_APPLIED);
        CHECK_EQ_U64(test, itembook_kit_end(1, STEP + offset, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_APPLIED);
    }
    CHECK_EQ_U64(test, itembook_kit_limit(1, 0, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_WORK_FAULTS);
    CHECK_EQ_U64(test, itembook_kit_go_on(1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_TOKENS);
    itembook_kit_remember();
    refused(test, itembook_kit_go_on(1), ITEMBOOK_NOTHING_TO_ASK);
    CHECK_EQ_U64(test, itembook_kit_limit(1, 100, UINT32_MAX), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
}

static void t_a_limit_needs_an_open_item(ctest_t *test) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    (void)itembook_kit_open(2, 0);
    (void)itembook_kit_close(2);
    itembook_kit_remember();
    refused(test, itembook_kit_limit(UNKNOWN, 10, 1), ITEMBOOK_NO_SUCH_ITEM);
    refused(test, itembook_kit_limit(2, 10, 1), ITEMBOOK_ITEM_CLOSED);
    CHECK_EQ_U64(test, itembook_kit_limit(1, 10, 1), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    CHECK_EQ_U64(test, itembook_kit_limit(1, 10, 1), ITEMBOOK_APPLIED);
    CHECK(test, itembook_kit_unchanged());
}

CTEST_SUITE("itembook_spend",
            {"r14_at_the_limit_nothing_new_starts", t_r14_at_the_limit_nothing_new_starts},
            {"minutes_are_counted_in_seconds", t_minutes_are_counted_in_seconds},
            {"without_a_limit_nothing_ends", t_without_a_limit_nothing_ends},
            {"not_known_is_not_nothing", t_not_known_is_not_nothing},
            {"money_stops_nothing", t_money_stops_nothing},
            {"an_empty_root_holds_all_its_children", t_an_empty_root_holds_all_its_children},
            {"only_the_root_asks_when_it_is_empty", t_only_the_root_asks_when_it_is_empty},
            {"an_answer_counts_while_the_root_is_empty", t_an_answer_counts_while_the_root_is_empty},
            {"a_child_has_its_own_limit_too", t_a_child_has_its_own_limit_too},
            {"a_middle_item_holds_nobody_below_it", t_a_middle_item_holds_nobody_below_it},
            {"a_limit_of_nothing_asks_at_once", t_a_limit_of_nothing_asks_at_once},
            {"a_sum_never_turns_over", t_a_sum_never_turns_over},
            {"tries_are_asked_before_the_limit", t_tries_are_asked_before_the_limit},
            {"a_limit_needs_an_open_item", t_a_limit_needs_an_open_item})

