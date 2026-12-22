#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/factory_work/run/run_ledger/tests/ledger_bench.h"
#include "systems/factory_work/run/steps/steps.h"

enum { LEDGER_RUN = 7, LEDGER_OTHER = 8, LEDGER_ASKED_US = 1000000, LEDGER_START_US = 1200000, LEDGER_END_US = 5000000, LEDGER_PATCH_US = 6000000 };

static bool bytes_are(const unsigned char *bytes, uint32_t len, unsigned char value) {
    for (uint32_t index = 0; index < len; index++) {
        if (bytes[index] != value) return false;
    }
    return true;
}

static void open_ready_run(ctest_t *test) {
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_answered(LEDGER_RUN, LEDGER_BENCH_ISSUE, RUN_VERB_START, LEDGER_ASKED_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_proc_started(LEDGER_RUN, LEDGER_START_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_ended(LEDGER_RUN, 0, RUN_AGENT_SUCCESS, LEDGER_END_US), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_patch_ready(LEDGER_RUN, LEDGER_PATCH_US), EVTEST_OK);
}

static const run_ledger_row *said_row(ctest_t *test, run_said_ready event) {
    memset(event.hash, LEDGER_BENCH_REPORT_FILL, sizeof event.hash);
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_SAID_READY, &event, sizeof event, LEDGER_PATCH_US), EVTEST_OK);
    return run_ledger_find(ledger_bench_book(), LEDGER_RUN);
}

static void check_kept(ctest_t *test, const run_ledger_said *said) {
    CHECK(test, said->message == 1u && said->bytes == 900u);
    CHECK(test, said->commands == UINT16_MAX && said->failed == 9u);
    CHECK(test, bytes_are(said->hash, sizeof said->hash, LEDGER_BENCH_REPORT_FILL));
}

static void t_what_the_agent_said_is_kept_beside_the_phase(ctest_t *test) {
    const run_ledger_row *row;
    open_ready_run(test);
    CHECK(test, !run_ledger_has_said(run_ledger_find(ledger_bench_book(), LEDGER_RUN)));
    row = said_row(test, (run_said_ready){.run_id = LEDGER_RUN, .bytes = 900, .commands = UINT32_MAX, .failed = 9, .status = RUN_SAID_WHOLE,
                                          .message = 1});
    CHECK(test, row != NULL && run_ledger_has_said(row) && row->phase == RUN_PHASE_READY);
    if (row != NULL) check_kept(test, &row->said);
}

static void t_words_that_were_not_read_are_known_too(ctest_t *test) {
    const run_ledger_row *row;
    open_ready_run(test);
    row = run_ledger_find(ledger_bench_book(), LEDGER_RUN);
    CHECK(test, row->has_report == 1u && !run_ledger_has_words(row));
    row = said_row(test, (run_said_ready){.run_id = LEDGER_RUN, .status = RUN_SAID_UNREAD});
    CHECK(test, !run_ledger_has_said(row) && run_ledger_has_words(row));
    (void)said_row(test, (run_said_ready){.run_id = LEDGER_OTHER, .bytes = 1, .status = RUN_SAID_WHOLE});
    CHECK_EQ_U64(test, ledger_bench_book()->used, 1u);
    CHECK(test, !run_ledger_has_said(NULL) && !run_ledger_has_words(NULL));
}

static void t_output_on_its_way_is_not_called_unread(ctest_t *test) {
    io_blob_close other = {.stream = steps_id(LEDGER_RUN, STEPS_BRIEF_FIRST), .parts = 1, .bytes = 8};
    io_blob_close list = {.stream = steps_id(LEDGER_RUN, STEPS_SAID), .parts = 1, .bytes = 8};
    open_ready_run(test);
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_IO_BLOB_CLOSE, &other, sizeof other, LEDGER_PATCH_US), EVTEST_OK);
    CHECK_EQ_U64(test, run_ledger_find(ledger_bench_book(), LEDGER_RUN)->said.status, 0u);
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_IO_BLOB_CLOSE, &list, sizeof list, LEDGER_PATCH_US), EVTEST_OK);
    CHECK_EQ_U64(test, run_ledger_find(ledger_bench_book(), LEDGER_RUN)->said.status, RUN_SAID_READING);
    CHECK_EQ_U64(test, said_row(test, (run_said_ready){.run_id = LEDGER_RUN, .status = RUN_SAID_BUSY})->said.status, RUN_SAID_BUSY);
    CHECK_EQ_I64(test, ledger_bench_fold(RUN_IO_BLOB_CLOSE, &list, sizeof list, LEDGER_PATCH_US), EVTEST_OK);
    CHECK_EQ_U64(test, run_ledger_find(ledger_bench_book(), LEDGER_RUN)->said.status, RUN_SAID_BUSY);
}

CTEST_SUITE("run_ledger_said",
            {"what_the_agent_said_is_kept_beside_the_phase", t_what_the_agent_said_is_kept_beside_the_phase},
            {"words_that_were_not_read_are_known_too", t_words_that_were_not_read_are_known_too},
            {"output_on_its_way_is_not_called_unread", t_output_on_its_way_is_not_called_unread})
