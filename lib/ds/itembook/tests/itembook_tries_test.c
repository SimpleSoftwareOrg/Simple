#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"

enum { STEP = 101, UNKNOWN = 99 };

static void refused(ctest_t *test, itembook_rc answer, itembook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, itembook_kit_unchanged());
}

static itembook_rc fail_step(uint64_t item, uint64_t step, itembook_costs costs) {
    itembook_rc rc = itembook_kit_start(item, step);
    if (rc != ITEMBOOK_APPLIED) return rc;
    return itembook_kit_end(item, step, costs);
}

static void fail_work(ctest_t *test, uint64_t item, uint64_t first, uint64_t count) {
    for (uint64_t offset = 0; offset < count; offset++) {
        CHECK_EQ_U64(test, fail_step(item, first + offset, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_APPLIED);
    }
}

static void fail_outside(ctest_t *test, uint64_t item, uint64_t first, uint64_t count) {
    for (uint64_t offset = 0; offset < count; offset++) {
        CHECK_EQ_U64(test, fail_step(item, first + offset, ITEMBOOK_FAULT_FROM_OUTSIDE), ITEMBOOK_APPLIED);
    }
}

static void open_three(void) {
    (void)itembook_kit_begin(KIT_FEW);
    (void)itembook_kit_open(1, 0);
    (void)itembook_kit_open(2, 0);
    (void)itembook_kit_open(3, 0);
}

static void check_work_item(ctest_t *test) {
    fail_work(test, 1, STEP, 2);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_left(1).work_tries, 1);
    CHECK_EQ_U64(test, fail_step(1, STEP + 2, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_WORK_FAULTS);
    CHECK_EQ_U64(test, itembook_kit_left(1).work_tries, 0);
    itembook_kit_remember();
    refused(test, itembook_kit_start(1, STEP + 3), ITEMBOOK_IS_STUCK);
}

static void check_outside_item(ctest_t *test) {
    fail_outside(test, 2, STEP + 10, 4);
    CHECK_EQ_U64(test, itembook_kit_asks(2), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_left(2).outside_tries, 1);
    CHECK_EQ_U64(test, fail_step(2, STEP + 14, ITEMBOOK_FAULT_FROM_OUTSIDE), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(2), ITEMBOOK_ASKS_OUTSIDE_FAULTS);
    CHECK_EQ_U64(test, itembook_kit_left(2).outside_tries, 0);
    itembook_kit_remember();
    refused(test, itembook_kit_start(2, STEP + 15), ITEMBOOK_IS_STUCK);
    CHECK_EQ_U64(test, itembook_kit_go_on(2), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(2), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_left(2).work_tries, ITEMBOOK_WORK_TRIES);
    CHECK_EQ_U64(test, itembook_kit_left(2).outside_tries, ITEMBOOK_OUTSIDE_TRIES);
}

static void t_r15_three_faults_of_the_work_ask_one_question(ctest_t *test) {
    open_three();
    check_work_item(test);
    check_outside_item(test);
    for (uint64_t offset = 0; offset < 8; offset++) CHECK_EQ_U64(test, itembook_kit_start(3, STEP + 20 + offset), ITEMBOOK_APPLIED);
    for (uint64_t offset = 0; offset < 3; offset++) CHECK_EQ_U64(test, itembook_kit_end(3, STEP + 20 + offset, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_APPLIED);
    for (uint64_t offset = 3; offset < 8; offset++) CHECK_EQ_U64(test, itembook_kit_end(3, STEP + 20 + offset, ITEMBOOK_FAULT_FROM_OUTSIDE), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(3), ITEMBOOK_ASKS_WORK_FAULTS);
    CHECK_EQ_U64(test, itembook_kit_go_on(3), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(3), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_left(3).work_tries, ITEMBOOK_WORK_TRIES);
    CHECK_EQ_U64(test, itembook_kit_left(3).outside_tries, ITEMBOOK_OUTSIDE_TRIES);
    itembook_kit_remember();
    refused(test, itembook_kit_go_on(3), ITEMBOOK_NOTHING_TO_ASK);
}

static void t_a_machine_that_went_away_costs_no_try_of_the_work(ctest_t *test) {
    itembook_room left;
    const itembook_row *row;
    open_three();
    fail_outside(test, 1, STEP, 4);
    fail_work(test, 1, STEP + 4, 2);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
    left = itembook_kit_left(1);
    CHECK_EQ_U64(test, left.work_tries, 1);
    CHECK_EQ_U64(test, left.outside_tries, 1);
    row = itembook_kit_row(1);
    CHECK_EQ_U64(test, row->tries.work, 2);
    CHECK_EQ_U64(test, row->tries.outside, 4);
}

static void t_a_used_up_account_costs_nothing(ctest_t *test) {
    itembook_room left;
    const itembook_row *row;
    open_three();
    for (uint64_t offset = 0; offset < 10; offset++) CHECK_EQ_U64(test, itembook_kit_spend(1, STEP + offset, 7, 60), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
    left = itembook_kit_left(1);
    CHECK_EQ_U64(test, left.work_tries, ITEMBOOK_WORK_TRIES);
    CHECK_EQ_U64(test, left.outside_tries, ITEMBOOK_OUTSIDE_TRIES);
    row = itembook_kit_row(1);
    CHECK_EQ_U64(test, row->used.tokens, 70);
    CHECK_EQ_U64(test, row->used.seconds, 600);
}

static void t_the_same_end_twice_is_counted_once(ctest_t *test) {
    const itembook *book = itembook_kit_begin(KIT_FEW);
    itembook_end fact = {.item = {.seq = 1}, .step = {.seq = STEP}, .tokens = 500, .money = 9, .seconds = 60, .costs = ITEMBOOK_FAULT_OF_THE_WORK};
    const itembook_row *row;
    (void)itembook_kit_open(1, 0);
    (void)itembook_kit_open(2, 0);
    CHECK_EQ_U64(test, itembook_kit_start(1, STEP), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_start(1, STEP + 2), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_step_ended(book, &fact), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_step_ended(book, &fact), ITEMBOOK_STEP_NOT_OPEN);
    refused(test, itembook_kit_end(1, STEP + 1, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_STEP_NOT_OPEN);
    refused(test, itembook_kit_end(2, STEP + 2, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_STEP_NOT_OPEN);
    row = itembook_kit_row(1);
    CHECK_EQ_U64(test, row->tries.work, 1);
    CHECK_EQ_U64(test, row->used.tokens, 500);
    CHECK_EQ_U64(test, row->used.money, 9);
    CHECK_EQ_U64(test, row->used.seconds, 60);
}

static void t_after_go_on_it_has_new_tries_and_the_counts_stay(ctest_t *test) {
    open_three();
    fail_work(test, 1, STEP, 3);
    CHECK_EQ_U64(test, itembook_kit_go_on(1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, itembook_kit_row(1)->tries.work, 3);
    CHECK_EQ_U64(test, itembook_kit_left(1).work_tries, ITEMBOOK_WORK_TRIES);
    fail_work(test, 1, STEP + 3, 2);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_NOTHING);
    CHECK_EQ_U64(test, fail_step(1, STEP + 5, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_asks(1), ITEMBOOK_ASKS_WORK_FAULTS);
    CHECK_EQ_U64(test, itembook_kit_row(1)->tries.work, 6);
}

static void t_a_step_that_began_before_the_limit_still_counts(ctest_t *test) {
    open_three();
    for (uint64_t offset = 0; offset < 4; offset++) CHECK_EQ_U64(test, itembook_kit_start(1, STEP + offset), ITEMBOOK_APPLIED);
    for (uint64_t offset = 0; offset < 3; offset++) CHECK_EQ_U64(test, itembook_kit_end(1, STEP + offset, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_kit_start(1, STEP + 4), ITEMBOOK_IS_STUCK);
    CHECK_EQ_U64(test, itembook_kit_state_steps(), 1);
    CHECK_EQ_U64(test, itembook_kit_end(1, STEP + 3, ITEMBOOK_FAULT_OF_THE_WORK), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_row(1)->tries.work, 4);
    CHECK_EQ_U64(test, itembook_kit_left(1).work_tries, 0);
    CHECK_EQ_U64(test, itembook_kit_go_on(1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_left(1).work_tries, ITEMBOOK_WORK_TRIES);
}

static void t_a_step_begins_once_and_has_an_item(ctest_t *test) {
    open_three();
    (void)itembook_kit_close(3);
    CHECK_EQ_U64(test, itembook_kit_start(1, STEP), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_kit_start(1, STEP), ITEMBOOK_STEP_KNOWN);
    refused(test, itembook_kit_start(2, STEP), ITEMBOOK_STEP_KNOWN);
    refused(test, itembook_kit_start(1, 0), ITEMBOOK_NO_KEY);
    refused(test, itembook_kit_start(UNKNOWN, STEP + 1), ITEMBOOK_NO_SUCH_ITEM);
    refused(test, itembook_kit_start(3, STEP + 1), ITEMBOOK_ITEM_CLOSED);
    refused(test, itembook_kit_end(1, STEP, (itembook_costs)3), ITEMBOOK_UNKNOWN_VALUE);
}

static void t_4096_steps_run_and_no_more(ctest_t *test) {
    open_three();
    for (uint64_t offset = 0; offset < ITEMBOOK_STEPS_MOST; offset++) CHECK_EQ_U64(test, itembook_kit_start(1, STEP + offset), ITEMBOOK_APPLIED);
    itembook_kit_remember();
    refused(test, itembook_kit_start(1, STEP + ITEMBOOK_STEPS_MOST), ITEMBOOK_STEPS_FULL);
    CHECK_EQ_U64(test, itembook_kit_end(1, STEP, ITEMBOOK_COSTS_NO_TRY), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_start(1, STEP + ITEMBOOK_STEPS_MOST), ITEMBOOK_APPLIED);
}

static void t_a_close_forgets_the_running_steps(ctest_t *test) {
    open_three();
    CHECK_EQ_U64(test, itembook_kit_start(1, STEP), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_start(2, STEP + 100), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_start(1, STEP + 1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_start(1, STEP + 2), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_close(1), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_state_steps(), 1);
    itembook_kit_remember();
    refused(test, itembook_kit_end(1, STEP + 2, ITEMBOOK_COSTS_NO_TRY), ITEMBOOK_ITEM_CLOSED);
    CHECK_EQ_U64(test, itembook_kit_end(2, STEP + 100, ITEMBOOK_COSTS_NO_TRY), ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, itembook_kit_state_steps(), 0);
}

CTEST_SUITE("itembook_tries",
            {"r15_three_faults_of_the_work_ask_one_question", t_r15_three_faults_of_the_work_ask_one_question},
            {"a_machine_that_went_away_costs_no_try_of_the_work", t_a_machine_that_went_away_costs_no_try_of_the_work},
            {"a_used_up_account_costs_nothing", t_a_used_up_account_costs_nothing},
            {"the_same_end_twice_is_counted_once", t_the_same_end_twice_is_counted_once},
            {"after_go_on_it_has_new_tries_and_the_counts_stay", t_after_go_on_it_has_new_tries_and_the_counts_stay},
            {"a_step_that_began_before_the_limit_still_counts", t_a_step_that_began_before_the_limit_still_counts},
            {"a_step_begins_once_and_has_an_item", t_a_step_begins_once_and_has_an_item},
            {"4096_steps_run_and_no_more", t_4096_steps_run_and_no_more},
            {"a_close_forgets_the_running_steps", t_a_close_forgets_the_running_steps})

