#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

enum { LIVE_CALL = 5, BACKFILL_CALL = 6, NOT_LIVE = 5, START_S = BENCH_NOW_S, FAIL_S = BENCH_NOW_S + 30, BACKFILLS = 40 };

static const uint16_t not_live[NOT_LIVE] = {0, ICASH_OP_GROUP_UPDATE + 1, ICASH_OP_GROUP_UPDATE + 2, 255, UINT16_MAX};

static outside_status_adapter before;

static bool icash_start(uint32_t call, uint16_t operation, int64_t seconds) {
    icash_started started;
    memset(&started, 0, sizeof started);
    started.call = call;
    started.operation = operation;
    return outside_status_bench_fold_at(ICASH_STARTED, &started, sizeof started, outside_status_bench_us(seconds)) == EVTEST_OK;
}

static bool icash_end(uint32_t call, uint16_t operation, uint8_t outcome, int64_t seconds) {
    outside_status_bench_result end = outside_status_bench_done(call, outcome, seconds);
    end.operation = operation;
    end.answer = ICASH_ANSWER_NONE;
    return outside_status_bench_end(OUTSIDE_STATUS_ICASH, &end);
}

static bool unchanged(void) {
    return memcmp(&before, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH), sizeof before) == 0;
}

static bool scene(bool live_open) {
    if (!outside_status_bench_reset()) return false;
    if (live_open && !icash_start(LIVE_CALL, ICASH_OP_COMPLETED, START_S)) return false;
    before = *outside_status_bench_adapter(OUTSIDE_STATUS_ICASH);
    return true;
}

static void t_a_backfill_call_opens_and_closes_nothing(ctest_t *test) {
    for (uint32_t open = 0; open < 2; open++) {
        for (uint32_t index = 0; index < NOT_LIVE; index++) {
            CHECK(test, scene(open == 1) && icash_start(BACKFILL_CALL, not_live[index], START_S + 1));
            CHECK(test, unchanged());
            CHECK(test, icash_end(BACKFILL_CALL, not_live[index], OUTCALL_OUTCOME_OK, START_S + 2));
            CHECK(test, icash_end(BACKFILL_CALL, not_live[index], OUTCALL_OUTCOME_TIMEOUT, START_S + 3));
            CHECK(test, unchanged());
        }
    }
}

static void t_a_backfill_end_with_the_live_call_number_closes_nothing(ctest_t *test) {
    for (uint32_t index = 0; index < NOT_LIVE; index++) {
        CHECK(test, scene(true));
        CHECK(test, icash_end(LIVE_CALL, not_live[index], OUTCALL_OUTCOME_OK, START_S + 2));
        CHECK(test, unchanged());
        CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->call, LIVE_CALL);
    }
}

static bool backfill_successes(uint32_t first_call, int64_t from_s) {
    for (uint32_t index = 0; index < BACKFILLS; index++) {
        uint32_t call = first_call + index;
        if (!icash_start(call, not_live[1], from_s + index)) return false;
        if (!icash_end(call, not_live[1], OUTCALL_OUTCOME_OK, from_s + index)) return false;
    }
    return true;
}

static void t_a_failing_live_pull_is_not_hidden_by_backfill_successes(ctest_t *test) {
    const outside_status_adapter *found;
    CHECK(test, scene(true));
    CHECK(test, backfill_successes(BACKFILL_CALL, START_S + 1));
    CHECK(test, icash_end(LIVE_CALL, ICASH_OP_COMPLETED, OUTCALL_OUTCOME_TIMEOUT, FAIL_S));
    CHECK(test, backfill_successes(BACKFILL_CALL + BACKFILLS, FAIL_S + 1));
    found = outside_status_bench_adapter(OUTSIDE_STATUS_ICASH);
    CHECK_EQ_I64(test, found->last_failure_s, FAIL_S);
    CHECK_EQ_U64(test, found->last_outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_I64(test, found->last_ok_s, 0);
    CHECK_EQ_U64(test, found->call, 0);
    CHECK_EQ_U64(test, found->skipped, 0);
}

static void t_a_live_success_after_backfill_still_counts(ctest_t *test) {
    const outside_status_adapter *found;
    CHECK(test, scene(true));
    CHECK(test, backfill_successes(BACKFILL_CALL, START_S + 1));
    CHECK(test, icash_end(LIVE_CALL, ICASH_OP_COMPLETED, OUTCALL_OUTCOME_OK, FAIL_S));
    found = outside_status_bench_adapter(OUTSIDE_STATUS_ICASH);
    CHECK_EQ_I64(test, found->last_ok_s, FAIL_S);
    CHECK_EQ_I64(test, found->last_failure_s, 0);
}

static void t_items_and_group_update_are_live_and_their_neighbours_are_not(ctest_t *test) {
    static const uint16_t live[] = {ICASH_OP_ITEMS, ICASH_OP_GROUP_UPDATE};
    CHECK_EQ_U64(test, ICASH_OP_ITEMS, 1);
    CHECK_EQ_U64(test, ICASH_OP_GROUP_UPDATE, 10);
    for (uint32_t index = 0; index < 2; index++) {
        CHECK(test, scene(false) && icash_start(LIVE_CALL, live[index], START_S));
        CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->call, LIVE_CALL);
        CHECK(test, icash_end(LIVE_CALL, live[index], OUTCALL_OUTCOME_OK, FAIL_S));
        CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->last_ok_s, FAIL_S);
    }
    CHECK_EQ_U64(test, not_live[0], 0);
    CHECK_EQ_U64(test, not_live[1], 11);
}

CTEST_SUITE("outside_status_backfill",
            {"a_backfill_call_opens_and_closes_nothing", t_a_backfill_call_opens_and_closes_nothing},
            {"a_backfill_end_with_the_live_call_number_closes_nothing",
             t_a_backfill_end_with_the_live_call_number_closes_nothing},
            {"a_failing_live_pull_is_not_hidden_by_backfill_successes",
             t_a_failing_live_pull_is_not_hidden_by_backfill_successes},
            {"a_live_success_after_backfill_still_counts", t_a_live_success_after_backfill_still_counts},
            {"items_and_group_update_are_live_and_their_neighbours_are_not",
             t_items_and_group_update_are_live_and_their_neighbours_are_not})
