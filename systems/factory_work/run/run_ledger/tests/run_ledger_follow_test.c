#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_ledger/tests/ledger_bench.h"

enum { PARENT_ID = 10u, CHILD_ID = 20u, RETRY_ID = 30u };

static void t_follows_sets_parent_and_tries_only_while_preparing(ctest_t *test) {
    const run_ledger_row *child;
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_answered(PARENT_ID, LEDGER_BENCH_ISSUE, RUN_VERB_START, 1000000), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_book()->rows[0].parent, 0u);
    CHECK_EQ_U64(test, ledger_bench_book()->rows[0].tries, 0u);
    CHECK_EQ_I64(test, ledger_bench_follows(999u, PARENT_ID, 1u, 2000000), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_answered(CHILD_ID, LEDGER_BENCH_ISSUE, RUN_VERB_RETRY, 3000000), EVTEST_OK);
    child = run_ledger_find(ledger_bench_book(), CHILD_ID);
    CHECK(test, child != NULL);
    CHECK_EQ_U64(test, child->source, RUN_SOURCE_TOOL);
    CHECK_EQ_U64(test, child->parent, 0u);
    CHECK_EQ_U64(test, child->tries, 0u);
    CHECK_EQ_I64(test, ledger_bench_follows(CHILD_ID, PARENT_ID, 2u, 4000000), EVTEST_OK);
    CHECK_EQ_U64(test, child->parent, PARENT_ID);
    CHECK_EQ_U64(test, child->tries, 2u);
    CHECK_EQ_I64(test, ledger_bench_proc_started(CHILD_ID, 5000000), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_follows(CHILD_ID, 77u, 3u, 6000000), EVTEST_OK);
    CHECK_EQ_U64(test, child->parent, PARENT_ID);
    CHECK_EQ_U64(test, child->tries, 2u);
}

static void t_follows_ignored_after_preparing_and_kept_on_refold(ctest_t *test) {
    static run_ledger_book saved;
    const run_ledger_row *retry;
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_answered(PARENT_ID, LEDGER_BENCH_ISSUE, RUN_VERB_START, 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_follows(PARENT_ID, 5u, 1u, 2000000), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_proc_started(PARENT_ID, 3000000), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_ended(PARENT_ID, 0, RUN_AGENT_SUCCESS, 4000000), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_follows(PARENT_ID, 99u, 3u, 5000000), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_patch_ready(PARENT_ID, 6000000), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_follows(PARENT_ID, 99u, 3u, 7000000), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_answered(RETRY_ID, LEDGER_BENCH_ISSUE, RUN_VERB_RETRY, 8000000), EVTEST_OK);
    retry = run_ledger_find(ledger_bench_book(), RETRY_ID);
    CHECK(test, retry != NULL && retry->parent == 0u && retry->tries == 0u);
    (void)memcpy(&saved, ledger_bench_book(), sizeof saved);
    CHECK_EQ_I64(test, ledger_bench_refold(), EVTEST_OK);
    CHECK_EQ_MEM(test, &saved, sizeof saved, ledger_bench_book(), sizeof saved);
}

CTEST_SUITE("run_ledger_follow",
            {"follows_sets_parent_and_tries_only_while_preparing", t_follows_sets_parent_and_tries_only_while_preparing},
            {"follows_ignored_after_preparing_and_kept_on_refold", t_follows_ignored_after_preparing_and_kept_on_refold})
