#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_order/tests/order_bench.h"

enum { ISSUE = 12, SECOND = 2, OLDER = 100 };

static const char patch_data[] = "diff --1\n";
static run_answered answer;

static uint8_t started(uint32_t project) {
    run_project_asked ask = {.call_seq = ORDER_BENCH_CALL, .project = project, .issue = ISSUE, .source = RUN_SOURCE_TOOL, .role = RUN_ROLE_BUILDING};
    memset(&answer, 0, sizeof answer);
    if (order_bench_project(&ask) != EVTEST_OK || !order_bench_answer(&answer)) return 0;
    return answer.answer;
}

static uint8_t said(uint8_t verb) {
    memset(&answer, 0, sizeof answer);
    if (order_bench_verb(verb, OLDER, 0) != EVTEST_OK || !order_bench_answer(&answer)) return 0;
    return answer.answer;
}

static bool older(uint8_t phase) {
    static run_ledger_row row;
    row = (run_ledger_row){.run_id = OLDER, .issue = ISSUE, .phase = phase, .verdict = RUN_PATCH_GOOD, .project = SECOND,
                           .patch_bytes = sizeof patch_data - 1u};
    memset(row.patch, 'p', sizeof row.patch);
    return order_bench_open() && order_bench_set_row(0u, &row) && order_bench_store(row.patch, patch_data, sizeof patch_data - 1u);
}

static uint8_t continued(void) {
    run_again_asked again = {.call_seq = ORDER_BENCH_CALL, .run_id = OLDER, .note_bytes = 1u, .source = RUN_SOURCE_TOOL};
    memset(again.patch, 'p', sizeof again.patch);
    memset(&answer, 0, sizeof answer);
    if (order_bench_again(&again, "n", 1u) != EVTEST_OK || !order_bench_answer(&answer)) return 0;
    return answer.answer;
}

static void t_a_held_project_starts_nothing(ctest_t *test) {
    CHECK(test, order_bench_open() && order_bench_knows(SECOND, PROJECT_OPEN, 1));
    CHECK_EQ_U64(test, started(SECOND), RUN_ANSWER_REFUSED);
    CHECK_EQ_U64(test, answer.run_id, 0u);
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK_EQ_U64(test, order_bench_ledger()->used, 0u);
    CHECK(test, order_bench_knows(SECOND, PROJECT_OPEN, 0));
    CHECK_EQ_U64(test, started(SECOND), RUN_ANSWER_TAKEN);
}

static void t_a_closed_project_starts_nothing(ctest_t *test) {
    CHECK(test, order_bench_open() && order_bench_knows(SECOND, PROJECT_CLOSED, 0));
    CHECK_EQ_U64(test, started(SECOND), RUN_ANSWER_REFUSED);
}

static void t_a_project_that_is_not_in_the_book_starts_nothing(ctest_t *test) {
    CHECK(test, order_bench_open() && order_bench_knows(RUN_PROJECT_FIRST, PROJECT_OPEN, 0));
    CHECK_EQ_U64(test, started(SECOND), RUN_ANSWER_REFUSED);
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
}

static void t_the_other_projects_go_on(ctest_t *test) {
    CHECK(test, order_bench_open() && order_bench_knows(SECOND, PROJECT_OPEN, 1));
    CHECK_EQ_U64(test, started(RUN_PROJECT_FIRST), RUN_ANSWER_TAKEN);
}

static void t_the_old_way_to_ask_is_held_with_project_one(ctest_t *test) {
    CHECK(test, order_bench_open() && order_bench_knows(RUN_PROJECT_FIRST, PROJECT_OPEN, 1));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_START, 0, ISSUE), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer) && answer.answer == RUN_ANSWER_REFUSED);
}

static void t_a_retry_and_a_follow_up_wait_too(ctest_t *test) {
    CHECK(test, older(RUN_PHASE_FAILED) && order_bench_knows(SECOND, PROJECT_OPEN, 1));
    CHECK_EQ_U64(test, said(RUN_VERB_RETRY), RUN_ANSWER_REFUSED);
    CHECK_EQ_U64(test, answer.run_id, OLDER);
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK(test, older(RUN_PHASE_READY) && order_bench_knows(SECOND, PROJECT_OPEN, 1));
    CHECK_EQ_U64(test, continued(), RUN_ANSWER_REFUSED);
    CHECK_EQ_U64(test, answer.run_id, OLDER);
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
}

static void t_a_finished_run_can_still_be_published_and_discarded(ctest_t *test) {
    CHECK(test, older(RUN_PHASE_READY) && order_bench_knows(SECOND, PROJECT_OPEN, 1));
    CHECK_EQ_U64(test, said(RUN_VERB_PUBLISH), RUN_ANSWER_TAKEN);
    CHECK(test, older(RUN_PHASE_FAILED) && order_bench_knows(SECOND, PROJECT_OPEN, 1));
    CHECK_EQ_U64(test, said(RUN_VERB_DISCARD), RUN_ANSWER_TAKEN);
}

CTEST_SUITE("run_order_held",
            {"a_held_project_starts_nothing", t_a_held_project_starts_nothing},
            {"a_closed_project_starts_nothing", t_a_closed_project_starts_nothing},
            {"a_project_that_is_not_in_the_book_starts_nothing", t_a_project_that_is_not_in_the_book_starts_nothing},
            {"the_other_projects_go_on", t_the_other_projects_go_on},
            {"the_old_way_to_ask_is_held_with_project_one", t_the_old_way_to_ask_is_held_with_project_one},
            {"a_retry_and_a_follow_up_wait_too", t_a_retry_and_a_follow_up_wait_too},
            {"a_finished_run_can_still_be_published_and_discarded", t_a_finished_run_can_still_be_published_and_discarded})
