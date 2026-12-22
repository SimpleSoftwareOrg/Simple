#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_ledger/tests/ledger_bench.h"

enum { LEDGER_RUN = 7, LEDGER_ASKED_US = 1000000, LEDGER_START_US = 1200000, LEDGER_END_US = 5000000,
       LEDGER_PATCH_US = 6000000, LEDGER_PUBLISH_US = 6500000, LEDGER_EXIT = 3 };

static void open_and_answer(ctest_t *test, uint64_t run_id) {
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_answered(run_id, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
}

static void open_and_ready(ctest_t *test, uint64_t run_id) {
    open_and_answer(test, run_id);
    CHECK_EQ_I64(test, ledger_bench_proc_started(run_id, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_ended(run_id, LEDGER_EXIT, RUN_AGENT_FAILED, LEDGER_END_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_patch_ready(run_id, LEDGER_PATCH_US), EVTEST_OK);
}

static void t_a_final_refusal_outlives_a_failed_discard(ctest_t *test) {
    for (uint32_t reason = RUN_WHY_BAD; reason <= RUN_WHY_UNCHECKED; reason++) {
        const run_ledger_row *row;
        uint8_t kept = reason == RUN_WHY_SECRET ? RUN_WHY_SECRET : 0;
        open_and_ready(test, LEDGER_RUN);
        CHECK_EQ_I64(test, ledger_bench_publish_wanted(LEDGER_RUN, LEDGER_PUBLISH_US), EVTEST_OK);
        CHECK_EQ_I64(test, ledger_bench_publish_failed(LEDGER_RUN, reason & UINT8_MAX, LEDGER_PUBLISH_US), EVTEST_OK);
        row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
        CHECK(test, row != NULL && row->refused == kept);
        CHECK_EQ_I64(test, ledger_bench_discard_wanted(LEDGER_RUN, LEDGER_PUBLISH_US), EVTEST_OK);
        CHECK_EQ_I64(test, ledger_bench_discarded(LEDGER_RUN, RUN_WHY_STORE, LEDGER_PUBLISH_US), EVTEST_OK);
        CHECK(test, row != NULL && row->reason == RUN_WHY_STORE && row->refused == kept);
    }
}

CTEST_SUITE("run_ledger_refusal", {"a_final_refusal_outlives_a_failed_discard", t_a_final_refusal_outlives_a_failed_discard})
