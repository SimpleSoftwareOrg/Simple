#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_order/tests/order_bench.h"

enum { ROW = 100, PULL = 812, MANY = 4, PHASES = 10 };

static bool freed_only(uint64_t run_id) {
    run_discard_wanted discard = {.run_id = 0};
    uint32_t len = 0;
    const unsigned char *payload = order_bench_sent(RUN_DISCARD_WANTED, &len);
    if (payload == NULL || len != sizeof discard || order_bench_outputs() != 1u) return false;
    memcpy(&discard, payload, sizeof discard);
    return discard.run_id == run_id;
}

static bool seen_frees(uint64_t run_id, uint32_t pull, uint8_t state) {
    return order_bench_seen(run_id, pull, state) == EVTEST_OK && order_bench_outputs() != 0u;
}

static bool one_run(uint8_t phase) {
    static const uint32_t pulls[] = {PULL};
    return order_bench_open() && order_bench_rows(&phase, 1u) && order_bench_pulls(pulls, 1u);
}

static void t_a_merge_frees_the_run_once(ctest_t *test) {
    const run_ledger_row *row = &order_bench_ledger()->rows[0];
    CHECK(test, one_run(RUN_PHASE_PUBLISHED));
    CHECK(test, !seen_frees(ROW, PULL, RUN_PULL_OPEN));
    CHECK(test, seen_frees(ROW, PULL, RUN_PULL_MERGED) && freed_only(ROW));
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_DISCARDING);
    CHECK(test, run_ledger_freed(row));
    CHECK(test, !seen_frees(ROW, PULL, RUN_PULL_MERGED));
    CHECK_EQ_I64(test, order_bench_discarded(ROW, RUN_DISCARDED_DONE), EVTEST_OK);
    CHECK(test, !seen_frees(ROW, PULL, RUN_PULL_MERGED));
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_DISCARDED);
    CHECK(test, run_ledger_freed(row));
    CHECK_EQ_U64(test, row->pull, PULL);
    CHECK_EQ_I64(test, row->patch[0], 'p');
    CHECK_EQ_I64(test, row->report[0], 'r');
}

static void t_nothing_but_its_own_merge_frees_a_run(ctest_t *test) {
    static const uint32_t none[] = {0};
    CHECK(test, one_run(RUN_PHASE_PUBLISHED));
    CHECK(test, !seen_frees(ROW, PULL, RUN_PULL_OPEN));
    CHECK(test, !seen_frees(ROW, PULL, RUN_PULL_CLOSED));
    CHECK(test, !seen_frees(ROW, PULL, 0));
    CHECK(test, !seen_frees(ROW, PULL + 1u, RUN_PULL_MERGED));
    CHECK(test, !seen_frees(ROW + 1u, PULL, RUN_PULL_MERGED));
    CHECK(test, !seen_frees(0, PULL, RUN_PULL_MERGED));
    CHECK_EQ_U64(test, order_bench_ledger()->rows[0].phase, RUN_PHASE_PUBLISHED);
    CHECK(test, order_bench_pulls(none, 1u));
    CHECK(test, !seen_frees(ROW, 0, RUN_PULL_MERGED));
}

static void t_only_an_ended_run_is_freed(ctest_t *test) {
    static const bool expected[PHASES] = {[RUN_PHASE_READY] = true, [RUN_PHASE_PUBLISHED] = true, [RUN_PHASE_FAILED] = true};
    for (uint32_t phase = RUN_PHASE_PREPARING; phase < PHASES; phase++) {
        CHECK(test, one_run(phase & UINT8_MAX));
        CHECK_EQ_U64(test, seen_frees(ROW, PULL, RUN_PULL_MERGED), expected[phase]);
    }
}

static bool many_runs(uint32_t merged) {
    static const uint8_t others[MANY] = {RUN_PHASE_RUNNING, RUN_PHASE_READY, RUN_PHASE_PUBLISHED, RUN_PHASE_PREPARING};
    uint8_t phases[MANY];
    uint32_t pulls[MANY];
    for (uint32_t index = 0; index < MANY; index++) {
        phases[index] = index == merged ? RUN_PHASE_PUBLISHED : others[index];
        pulls[index] = phases[index] == RUN_PHASE_PUBLISHED ? PULL + index : 0u;
    }
    return order_bench_open() && order_bench_rows(phases, MANY) && order_bench_pulls(pulls, MANY);
}

static void t_a_merged_run_frees_only_itself(ctest_t *test) {
    static run_ledger_book before;
    for (uint32_t merged = 0; merged < MANY; merged++) {
        uint64_t run_id = ROW * (merged + 1ull);
        CHECK(test, many_runs(merged));
        before = *order_bench_ledger();
        CHECK(test, seen_frees(run_id, PULL + merged, RUN_PULL_MERGED) && freed_only(run_id));
        for (uint32_t index = 0; index < MANY; index++) {
            const run_ledger_row *row = &order_bench_ledger()->rows[index];
            if (index == merged) CHECK_EQ_U64(test, row->phase, RUN_PHASE_DISCARDING);
            else CHECK_EQ_MEM(test, row, sizeof *row, &before.rows[index], sizeof *row);
        }
    }
}

static void t_a_merge_told_for_another_run_frees_none(ctest_t *test) {
    static run_ledger_book before;
    CHECK(test, many_runs(0));
    before = *order_bench_ledger();
    for (uint32_t index = 1; index < MANY; index++) {
        CHECK(test, !seen_frees(ROW * (index + 1ull), PULL, RUN_PULL_MERGED));
    }
    CHECK_EQ_MEM(test, order_bench_ledger(), sizeof before, &before, sizeof before);
}

static void t_a_person_who_was_first_is_named(ctest_t *test) {
    const run_ledger_row *row = &order_bench_ledger()->rows[0];
    CHECK(test, one_run(RUN_PHASE_PUBLISHED));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_DISCARD, ROW, 0), EVTEST_OK);
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_DISCARDING);
    CHECK(test, !seen_frees(ROW, PULL, RUN_PULL_MERGED));
    CHECK_EQ_I64(test, order_bench_discarded(ROW, RUN_DISCARDED_DONE), EVTEST_OK);
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_DISCARDED);
    CHECK(test, !run_ledger_freed(row));
}

static void t_a_failed_freeing_can_be_asked_for_again(ctest_t *test) {
    const run_ledger_row *row = &order_bench_ledger()->rows[0];
    CHECK(test, one_run(RUN_PHASE_PUBLISHED));
    CHECK(test, seen_frees(ROW, PULL, RUN_PULL_MERGED));
    CHECK_EQ_I64(test, order_bench_discarded(ROW, RUN_WHY_ENDED), EVTEST_OK);
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_PUBLISHED);
    CHECK_EQ_U64(test, row->stage, RUN_STAGE_DISCARD);
    CHECK_EQ_U64(test, order_bench_outputs(), 0u);
    CHECK(test, !seen_frees(ROW, PULL, RUN_PULL_MERGED));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_DISCARD, ROW, 0), EVTEST_OK);
    CHECK_EQ_I64(test, order_bench_discarded(ROW, RUN_DISCARDED_DONE), EVTEST_OK);
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_DISCARDED);
    CHECK(test, !run_ledger_freed(row));
}

static void t_the_factory_is_named_after_a_failed_try_by_hand(ctest_t *test) {
    const run_ledger_row *row = &order_bench_ledger()->rows[0];
    CHECK(test, one_run(RUN_PHASE_PUBLISHED));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_DISCARD, ROW, 0), EVTEST_OK);
    CHECK_EQ_I64(test, order_bench_discarded(ROW, RUN_WHY_ENDED), EVTEST_OK);
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_PUBLISHED);
    CHECK(test, seen_frees(ROW, PULL, RUN_PULL_MERGED) && freed_only(ROW));
    CHECK_EQ_I64(test, order_bench_discarded(ROW, RUN_DISCARDED_DONE), EVTEST_OK);
    CHECK_EQ_U64(test, row->phase, RUN_PHASE_DISCARDED);
    CHECK(test, run_ledger_freed(row));
}

CTEST_SUITE("run_order_free",
            {"a_merge_frees_the_run_once", t_a_merge_frees_the_run_once},
            {"nothing_but_its_own_merge_frees_a_run", t_nothing_but_its_own_merge_frees_a_run},
            {"only_an_ended_run_is_freed", t_only_an_ended_run_is_freed},
            {"a_merged_run_frees_only_itself", t_a_merged_run_frees_only_itself},
            {"a_merge_told_for_another_run_frees_none", t_a_merge_told_for_another_run_frees_none},
            {"a_person_who_was_first_is_named", t_a_person_who_was_first_is_named},
            {"a_failed_freeing_can_be_asked_for_again", t_a_failed_freeing_can_be_asked_for_again},
            {"the_factory_is_named_after_a_failed_try_by_hand", t_the_factory_is_named_after_a_failed_try_by_hand})
