#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_ledger/tests/ledger_bench.h"

enum {
    LEDGER_RUN = 7,
    LEDGER_ASKED_US = 1000000,
    LEDGER_START_US = 1200000,
    LEDGER_USAGE1_US = 1500000,
    LEDGER_USAGE2_US = 1600000,
    LEDGER_END_US = 5000000,
    LEDGER_PATCH_US = 6000000,
    LEDGER_EXIT = 3
};

static void open_and_answer(ctest_t *test, uint64_t run_id) {
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_answered(run_id, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
}

static void t_eviction_skips_live_and_keeps_order(ctest_t *test) {
    const run_ledger_book *book;
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_answered(1u, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_answered(2u, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_proc_started(2u, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_ended(2u, LEDGER_EXIT, RUN_AGENT_FAILED, LEDGER_END_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_patch_ready(2u, LEDGER_PATCH_US), EVTEST_OK);
    for (uint64_t run_id = 3u; run_id <= 64u; run_id++) {
        CHECK_EQ_I64(test, ledger_bench_answered(run_id, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    }
    book = ledger_bench_book();
    CHECK_EQ_U64(test, book->used, 64u);
    CHECK_EQ_I64(test, ledger_bench_answered(65u, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_U64(test, book->used, 64u);
    CHECK_EQ_U64(test, book->evicted, 1u);
    CHECK_EQ_U64(test, book->rows[0].run_id, 1u);
    CHECK_EQ_U64(test, book->rows[1].run_id, 3u);
    CHECK_EQ_U64(test, book->rows[62].run_id, 64u);
    CHECK_EQ_U64(test, book->rows[63].run_id, 65u);
    CHECK(test, run_ledger_find(book, 2u) == NULL);
    CHECK(test, run_ledger_find(book, 65u) == &book->rows[63]);
    CHECK(test, run_ledger_live(book) == &book->rows[0]);
    CHECK(test, run_ledger_newest(book) == &book->rows[63]);
}

static evtest_rc answer_runs(uint64_t first, uint64_t last) {
    evtest_rc step_rc = EVTEST_OK;
    for (uint64_t run_id = first; run_id <= last && step_rc == EVTEST_OK; run_id++) {
        step_rc = ledger_bench_answered(run_id, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US);
    }
    return step_rc;
}

static evtest_rc ready_run(uint64_t run_id) {
    evtest_rc step_rc = ledger_bench_proc_started(run_id, LEDGER_START_US);
    if (step_rc == EVTEST_OK) step_rc = ledger_bench_ended(run_id, 0, RUN_AGENT_SUCCESS, LEDGER_END_US);
    if (step_rc == EVTEST_OK) step_rc = ledger_bench_patch_ready(run_id, LEDGER_PATCH_US);
    return step_rc;
}

static void t_eviction_keeps_what_went_on_from_a_listed_run(ctest_t *test) {
    const run_ledger_book *book;
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, answer_runs(1u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, ready_run(1u), EVTEST_OK);
    CHECK_EQ_I64(test, answer_runs(2u, 2u), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_follows(2u, 1u, 1u, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ready_run(2u), EVTEST_OK);
    CHECK_EQ_I64(test, answer_runs(3u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, ready_run(3u), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_discard_wanted(1u, LEDGER_END_US), EVTEST_OK);
    CHECK_EQ_I64(test, answer_runs(4u, 65u), EVTEST_OK);
    book = ledger_bench_book();
    CHECK(test, run_ledger_find(book, 2u) != NULL);
    CHECK(test, run_ledger_find(book, 3u) == NULL);
}

static void starts(ctest_t *test, uint64_t run_id) {
    CHECK_EQ_I64(test, ledger_bench_answered(run_id, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_proc_started(run_id, LEDGER_START_US), EVTEST_OK);
}

static void ends(ctest_t *test, uint64_t run_id) {
    CHECK_EQ_I64(test, ledger_bench_ended(run_id, LEDGER_EXIT, RUN_AGENT_FAILED, LEDGER_END_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_patch_ready(run_id, LEDGER_PATCH_US), EVTEST_OK);
}

static uint64_t beside(void) {
    const run_ledger_row *row = run_ledger_beside(ledger_bench_book());
    return row == NULL ? 0u : row->run_id;
}

static void t_the_run_beside_stays_until_the_next_start(ctest_t *test) {
    CHECK(test, ledger_bench_open());
    starts(test, 1u);
    CHECK_EQ_U64(test, beside(), 0u);
    starts(test, 2u);
    CHECK_EQ_U64(test, beside(), 1u);
    ends(test, 1u);
    CHECK_EQ_U64(test, beside(), 1u);
    CHECK_EQ_I64(test, ledger_bench_refold(), EVTEST_OK);
    starts(test, 3u);
    CHECK_EQ_U64(test, beside(), 2u);
    ends(test, 3u);
    CHECK_EQ_U64(test, beside(), 2u);
    ends(test, 2u);
    starts(test, 4u);
    CHECK_EQ_U64(test, beside(), 0u);
}

static void t_runs_one_after_the_other_have_none_beside(ctest_t *test) {
    CHECK(test, ledger_bench_open());
    for (uint64_t run_id = 1u; run_id <= LEDGER_RUN; run_id++) {
        starts(test, run_id);
        CHECK_EQ_U64(test, beside(), 0u);
        ends(test, run_id);
        CHECK_EQ_U64(test, beside(), 0u);
    }
    CHECK_EQ_I64(test, ledger_bench_refold(), EVTEST_OK);
    for (uint32_t index = 0; index < LEDGER_RUN; index++) CHECK_EQ_U64(test, ledger_bench_book()->rows[index].beside, 0u);
}

static void t_eviction_falls_back_to_oldest(ctest_t *test) {
    const run_ledger_book *book;
    CHECK(test, ledger_bench_open());
    for (uint64_t run_id = 1u; run_id <= 64u; run_id++) {
        CHECK_EQ_I64(test, ledger_bench_answered(run_id, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    }
    CHECK_EQ_I64(test, ledger_bench_answered(65u, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    book = ledger_bench_book();
    CHECK_EQ_U64(test, book->used, 64u);
    CHECK_EQ_U64(test, book->evicted, 1u);
    CHECK_EQ_U64(test, book->rows[0].run_id, 2u);
    CHECK_EQ_U64(test, book->rows[63].run_id, 65u);
    CHECK(test, run_ledger_find(book, 1u) == NULL);
}

static void t_usage_saturates_tokens_and_cost(ctest_t *test) {
    static const uint64_t high[RUN_AGENT_TOKEN_KINDS] = {UINT64_MAX, UINT64_MAX - 10u, 0u, 1u, 5u};
    static const uint64_t more[RUN_AGENT_TOKEN_KINDS] = {1u, 20u, UINT64_MAX, UINT64_MAX, UINT64_MAX};
    static const uint64_t maxed[RUN_AGENT_TOKEN_KINDS] = {UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX};
    const run_ledger_row *row;
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_usage(LEDGER_RUN, high, UINT64_MAX - 5u, LEDGER_USAGE1_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_usage(LEDGER_RUN, more, 10u, LEDGER_USAGE2_US), EVTEST_OK);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_MEM(test, row->tokens, sizeof row->tokens, maxed, sizeof maxed);
    CHECK_EQ_U64(test, row->cost_micro, UINT64_MAX);
}

static void t_usage_cost_only_with_has_cost(ctest_t *test) {
    static const uint64_t tokens[RUN_AGENT_TOKEN_KINDS] = {1u, 2u, 3u, 4u, 5u};
    const run_ledger_row *row;
    run_agent_usage usage = {.run_id = LEDGER_RUN, .step = 1u, .has_cost = 0u, .cost_micro = 999u};
    open_and_answer(test, LEDGER_RUN);
    (void)memcpy(usage.tokens, tokens, sizeof usage.tokens);
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_AGENT_USAGE, &usage, sizeof usage, LEDGER_USAGE1_US), EVTEST_OK);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->cost_micro, 0u);
    CHECK_EQ_MEM(test, row->tokens, sizeof row->tokens, tokens, sizeof tokens);
}

static evtest_rc limits_set(uint16_t steps) {
    run_limits_set event = {.run_id = LEDGER_RUN, .wall_limit_ms = RUN_MINUTE_MS, .steps = steps};
    return ledger_bench_fold(RUN_LIMITS_SET, &event, sizeof event, LEDGER_ASKED_US);
}

static evtest_rc limits_reached(void) {
    run_limits_reached event = {.run_id = LEDGER_RUN, .most = 9u, .limit = RUN_LIMIT_STEPS};
    return ledger_bench_fold(RUN_LIMITS_REACHED, &event, sizeof event, LEDGER_USAGE2_US);
}

static evtest_rc place_set(void) {
    run_place_set event = {.run_id = LEDGER_RUN, .place = RUN_PLACE_SECOND};
    return ledger_bench_fold(RUN_PLACE_SET, &event, sizeof event, LEDGER_ASKED_US);
}

static uint8_t halt_of(void) {
    const run_ledger_row *row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    return row == NULL ? UINT8_MAX : row->halt;
}

static void t_the_step_limit_is_kept_from_the_start(ctest_t *test) {
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_U64(test, ledger_bench_book()->rows[0].step_limit, 0u);
    CHECK_EQ_I64(test, limits_set(9u), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_book()->rows[0].step_limit, 9u);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, limits_set(10u), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_book()->rows[0].step_limit, 9u);
}

static void t_the_place_is_kept_only_while_a_run_is_being_prepared(ctest_t *test) {
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_U64(test, ledger_bench_book()->rows[0].place, 0u);
    CHECK_EQ_I64(test, place_set(), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_book()->rows[0].place, RUN_PLACE_SECOND);
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, place_set(), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_book()->rows[0].place, 0u);
}

static void t_the_first_one_to_stop_a_run_is_named(ctest_t *test) {
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, limits_reached(), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_reply(LEDGER_RUN, RUN_VERB_STOP, RUN_ANSWER_TAKEN, LEDGER_USAGE2_US), EVTEST_OK);
    CHECK_EQ_U64(test, halt_of(), RUN_HALT_STEPS);
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_reply(LEDGER_RUN, RUN_VERB_STOP, RUN_ANSWER_WRONG_STATE, LEDGER_USAGE1_US), EVTEST_OK);
    CHECK_EQ_U64(test, halt_of(), RUN_HALT_NONE);
    CHECK_EQ_I64(test, ledger_bench_reply(LEDGER_RUN, RUN_VERB_STOP, RUN_ANSWER_TAKEN, LEDGER_USAGE1_US), EVTEST_OK);
    CHECK_EQ_I64(test, limits_reached(), EVTEST_OK);
    CHECK_EQ_U64(test, halt_of(), RUN_HALT_PERSON);
}

static void t_a_limit_after_the_end_changes_nothing(ctest_t *test) {
    open_and_answer(test, LEDGER_RUN);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_ended(LEDGER_RUN, LEDGER_EXIT, RUN_AGENT_FAILED, LEDGER_END_US), EVTEST_OK);
    CHECK_EQ_I64(test, limits_reached(), EVTEST_OK);
    CHECK_EQ_U64(test, halt_of(), RUN_HALT_NONE);
}

CTEST_SUITE("run_ledger_limits",
            {"the_step_limit_is_kept_from_the_start", t_the_step_limit_is_kept_from_the_start},
            {"the_place_is_kept_only_while_a_run_is_being_prepared", t_the_place_is_kept_only_while_a_run_is_being_prepared},
            {"the_first_one_to_stop_a_run_is_named", t_the_first_one_to_stop_a_run_is_named},
            {"a_limit_after_the_end_changes_nothing", t_a_limit_after_the_end_changes_nothing},
            {"eviction_skips_live_and_keeps_order", t_eviction_skips_live_and_keeps_order},
            {"the_run_beside_stays_until_the_next_start", t_the_run_beside_stays_until_the_next_start},
            {"runs_one_after_the_other_have_none_beside", t_runs_one_after_the_other_have_none_beside},
            {"eviction_falls_back_to_oldest", t_eviction_falls_back_to_oldest},
            {"eviction_keeps_what_went_on_from_a_listed_run", t_eviction_keeps_what_went_on_from_a_listed_run},
            {"usage_saturates_tokens_and_cost", t_usage_saturates_tokens_and_cost},
            {"usage_cost_only_with_has_cost", t_usage_cost_only_with_has_cost})
