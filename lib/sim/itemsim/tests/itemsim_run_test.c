#include "ctest/ctest.h"
#include "lib/sim/itemsim/tests/itemsim_kit.h"

static uint32_t folds_done;
static itemsim_fact many_facts[ITEMSIM_LOG_MOST + 1];

static const stagetable_row endless_rows[] = {
    {
        .stage = STAGETABLE_INVESTIGATE,
        .name = "loop",
        .worker = STAGETABLE_AGENT,
        .doer = "investigator",
        .gets = STAGETABLE_WORDS,
        .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_READERS, STAGETABLE_AGAIN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_READERS},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_READERS,
        .name = "readers",
        .worker = STAGETABLE_AGENT,
        .doer = "reader",
        .gets = STAGETABLE_FINDINGS,
        .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_CLOSED, STAGETABLE_INVESTIGATE, STAGETABLE_NOWHERE, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_INVESTIGATE, STAGETABLE_CLOSED},
        .undone = STAGETABLE_STAYS,
    },
};

static const stagetable endless_table = {.own = {endless_rows, 2}, .work = STAGETABLE_INVESTIGATE};

static const itemsim_fact_spec one_spec = {ITEMSIM_FACT_ITEM_OPENED, "item.opened", "item", "item_intake", "itembook"};
static const itemsim_fact_spec unsent_spec = {ITEMSIM_FACT_ITEM_OPENED, "item.opened", "item", "", "itembook"};
static const itemsim_fact_spec unread_spec = {ITEMSIM_FACT_ITEM_OPENED, "item.opened", "item", "item_intake", ""};

static const itemsim_fact open_fact = {
    .kind = ITEMSIM_FACT_ITEM_OPENED, .item = 1, .cause = 1, .item_kind = ITEMBOOK_WISH, .origin = ITEMBOOK_OWNER,
    .sight = ITEMBOOK_PUBLIC, .table_kind = STAGETABLE_SMALL};

static const itemsim_fact pair_facts[] = {
    {.kind = ITEMSIM_FACT_ITEM_OPENED, .item = 1, .cause = 1, .item_kind = ITEMBOOK_WISH, .origin = ITEMBOOK_OWNER,
     .sight = ITEMBOOK_PUBLIC, .table_kind = STAGETABLE_SMALL},
    {.kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 1, .item = 1, .step = 10, .role = 3, .place = 1},
    {.kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = 2, .item = 1, .step = 11, .role = 3, .place = 1},
};

static const itemsim_fact closed_facts[] = {
    {.kind = ITEMSIM_FACT_ITEM_OPENED, .item = 1, .cause = 1, .item_kind = ITEMBOOK_WISH, .origin = ITEMBOOK_OWNER,
     .sight = ITEMBOOK_PUBLIC, .table_kind = STAGETABLE_SMALL},
    {.kind = ITEMSIM_FACT_ITEM_CLOSED, .minute = 1, .item = 1, .close_how = ITEMBOOK_DROPPED},
    {.kind = ITEMSIM_FACT_ITEM_OPENED, .minute = 2, .item = 2, .cause = 2, .item_kind = ITEMBOOK_WISH,
     .origin = ITEMBOOK_OWNER, .sight = ITEMBOOK_PUBLIC, .table_kind = STAGETABLE_SMALL},
};

static const itemsim_fact unfit_refusal[] = {
    {.kind = ITEMSIM_FACT_ITEM_OPENED, .item = 1, .cause = 1, .item_kind = ITEMBOOK_WISH, .origin = ITEMBOOK_OWNER,
     .sight = ITEMBOOK_PUBLIC, .table_kind = STAGETABLE_SMALL, .refused = ITEMSIM_E_BOOK_REFUSED},
};

static const itemsim_fact other_refusal[] = {
    {.kind = ITEMSIM_FACT_ITEM_CLOSED, .item = 1, .close_how = ITEMBOOK_DROPPED, .refused = ITEMSIM_E_BOOK_REFUSED},
};

static const itemsim_fact right_refusal[] = {
    {.kind = ITEMSIM_FACT_ITEM_CLOSED, .item = 1, .close_how = ITEMBOOK_DROPPED, .refused = ITEMSIM_E_CLOSED_CHANGED},
};

static itemsim_result run_facts(const itemsim_fact *facts, size_t count, itemsim_end_kind end, uint32_t runs) {
    itemsim_case entry = {.number = 1, .name = "planted", .summary = "planted", .expected_end = end,
                          .expected_runs = runs, .facts = facts, .fact_count = count, .primary_item = 1};
    return itemsim_run_case(&itemsim_kit_runner, &entry);
}

static itemsim_error fold_everybody_has_it(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    itemsim_error err = itemsim_fold(state, fact, scratch);
    state->meta[0].live_others = true;
    return err;
}

static itemsim_error fold_two_at_once(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    state->enforce_one_step = false;
    return itemsim_fold(state, fact, scratch);
}

static itemsim_error fold_touches_first(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    itemsim_error err = itemsim_fold(state, fact, scratch);
    state->meta[0].seen_count = state->fact_count;
    return err;
}

static itemsim_error fold_counts_calls(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    itemsim_error err = itemsim_fold(state, fact, scratch);
    folds_done = folds_done + 1u;
    state->holds_seen = folds_done;
    return err;
}

static itemsim_error fold_refuses_too_late(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    itemsim_error err = itemsim_fold(state, fact, scratch);
    state->holds_seen = 1u;
    return err;
}

static void t_a_planted_table_without_an_end_makes_the_run_fail(ctest_t *test) {
    itemsim_kit_reset();
    itemsim_kit_runner.tables[STAGETABLE_INVESTIGATION] = stagetable_of(STAGETABLE_INVESTIGATION);
    CHECK_EQ_U64(test, itemsim_run_case(&itemsim_kit_runner, itemsim_case_of(1)).error, ITEMSIM_OK);
    itemsim_kit_runner.tables[STAGETABLE_INVESTIGATION] = &endless_table;
    CHECK_EQ_U64(test, itemsim_run_case(&itemsim_kit_runner, itemsim_case_of(1)).error, ITEMSIM_E_TABLE_UNSOUND);
}

static void t_a_planted_fact_table_makes_the_run_fail(ctest_t *test) {
    itemsim_kit_reset();
    itemsim_kit_runner.specs = &one_spec;
    itemsim_kit_runner.spec_count = 1;
    CHECK_EQ_U64(test, itemsim_run_case(&itemsim_kit_runner, itemsim_case_of(1)).error, ITEMSIM_OK);
    itemsim_kit_runner.specs = &unsent_spec;
    CHECK_EQ_U64(test, itemsim_run_case(&itemsim_kit_runner, itemsim_case_of(1)).error, ITEMSIM_E_NO_SENDER);
    itemsim_kit_runner.specs = &unread_spec;
    CHECK_EQ_U64(test, itemsim_run_case(&itemsim_kit_runner, itemsim_case_of(1)).error, ITEMSIM_E_NO_READER);
}

static void t_a_planted_broken_state_makes_the_run_fail(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, run_facts(&open_fact, 1, ITEMSIM_END_STILL_OPEN, 0).error, ITEMSIM_OK);
    itemsim_kit_runner.fold = fold_everybody_has_it;
    CHECK_EQ_U64(test, run_facts(&open_fact, 1, ITEMSIM_END_STILL_OPEN, 0).error, ITEMSIM_E_UNAPPROVED);
}

static void t_a_planted_pair_of_steps_makes_the_run_fail(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, run_facts(pair_facts, 2, ITEMSIM_END_STILL_OPEN, 1).error, ITEMSIM_OK);
    itemsim_kit_runner.fold = fold_two_at_once;
    CHECK_EQ_U64(test, run_facts(pair_facts, 2, ITEMSIM_END_STILL_OPEN, 1).error, ITEMSIM_OK);
    CHECK_EQ_U64(test, run_facts(pair_facts, 3, ITEMSIM_END_STILL_OPEN, 2).error, ITEMSIM_E_DOUBLE_STEP);
}

static void t_a_closed_item_that_changes_makes_the_run_fail(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, run_facts(closed_facts, 3, ITEMSIM_END_DROPPED, 0).error, ITEMSIM_OK);
    itemsim_kit_runner.fold = fold_touches_first;
    CHECK_EQ_U64(test, run_facts(closed_facts, 2, ITEMSIM_END_DROPPED, 0).error, ITEMSIM_OK);
    CHECK_EQ_U64(test, run_facts(closed_facts, 3, ITEMSIM_END_DROPPED, 0).error, ITEMSIM_E_CLOSED_CHANGED);
}

static void t_folding_again_differs_and_the_run_fails(ctest_t *test) {
    itemsim_result result;
    itemsim_kit_reset();
    itemsim_kit_runner.fold = fold_counts_calls;
    folds_done = 0;
    result = run_facts(closed_facts, 3, ITEMSIM_END_DROPPED, 0);
    CHECK_EQ_U64(test, result.error, ITEMSIM_E_REPLAY_MISMATCH);
    CHECK(test, !result.replay_ok);
    CHECK_EQ_U64(test, itemsim_kit_runner.log_count, 1);
}

static void t_a_refusal_that_does_not_come_makes_the_run_fail(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, run_facts(unfit_refusal, 1, ITEMSIM_END_STILL_OPEN, 0).error, ITEMSIM_E_NOT_REFUSED);
    CHECK_EQ_U64(test, run_facts(other_refusal, 1, ITEMSIM_END_NONE, 0).error, ITEMSIM_E_NOT_REFUSED);
    CHECK_EQ_U64(test, run_facts(right_refusal, 1, ITEMSIM_END_NONE, 0).error, ITEMSIM_OK);
    CHECK_EQ_U64(test, run_facts(right_refusal, 1, ITEMSIM_END_NONE, 0).refusals, 1);
    itemsim_kit_runner.fold = fold_refuses_too_late;
    CHECK_EQ_U64(test, run_facts(right_refusal, 1, ITEMSIM_END_NONE, 0).error, ITEMSIM_E_NOT_REFUSED);
}

static void t_the_log_is_full_after_its_last_row(ctest_t *test) {
    itemsim_kit_reset();
    many_facts[0] = open_fact;
    for (size_t index = 1; index <= ITEMSIM_LOG_MOST; index++) {
        many_facts[index] = (itemsim_fact){.kind = ITEMSIM_FACT_ITEM_STEP_STILL, .item = 1};
    }
    CHECK_EQ_U64(test, run_facts(many_facts, ITEMSIM_LOG_MOST, ITEMSIM_END_STILL_OPEN, 0).error, ITEMSIM_OK);
    CHECK_EQ_U64(test, run_facts(many_facts, ITEMSIM_LOG_MOST + 1, ITEMSIM_END_STILL_OPEN, 0).error, ITEMSIM_E_LOG_FULL);
}

CTEST_SUITE("itemsim_run",
            {"a_planted_table_without_an_end_makes_the_run_fail", t_a_planted_table_without_an_end_makes_the_run_fail},
            {"a_planted_fact_table_makes_the_run_fail", t_a_planted_fact_table_makes_the_run_fail},
            {"a_planted_broken_state_makes_the_run_fail", t_a_planted_broken_state_makes_the_run_fail},
            {"a_planted_pair_of_steps_makes_the_run_fail", t_a_planted_pair_of_steps_makes_the_run_fail},
            {"a_closed_item_that_changes_makes_the_run_fail", t_a_closed_item_that_changes_makes_the_run_fail},
            {"folding_again_differs_and_the_run_fails", t_folding_again_differs_and_the_run_fails},
            {"a_refusal_that_does_not_come_makes_the_run_fail", t_a_refusal_that_does_not_come_makes_the_run_fail},
            {"the_log_is_full_after_its_last_row", t_the_log_is_full_after_its_last_row})
