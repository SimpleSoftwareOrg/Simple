#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_order/tests/order_bench.h"

enum { ISSUE = 12, OTHER_ISSUE = 13, SECOND = 2, OLDER = 100, ITEM = 41, PERSON = 5, STEP = 3, VERSION = 4, WALL = 60000, STEPS = 20 };

static run_answered answer;
static run_project_set set;

static bool two_at_once(void) {
    run_limit limit = {.runs = RUN_RUNS_MAX};
    return order_bench_step(RUN_LIMIT, &limit, sizeof limit) == EVTEST_OK;
}

static run_project_asked ask_of(uint32_t project, uint32_t issue) {
    return (run_project_asked){.call_seq = ORDER_BENCH_CALL, .item = ITEM, .project = project, .version = VERSION,
                               .issue = issue, .person = PERSON, .step_seq = STEP, .step_cluster = STEP + 1,
                               .step_epoch = STEP + 2, .wall_limit_ms = WALL, .steps = STEPS,
                               .given = RUN_GIVEN_ALL, .source = RUN_SOURCE_TOOL,
                               .role = RUN_ROLE_BUILDING, .starter = RUN_STARTER_SCRIPT};
}

static uint8_t asked(const run_project_asked *ask) {
    memset(&answer, 0, sizeof answer);
    if (order_bench_project(ask) != EVTEST_OK || !order_bench_answer(&answer)) return 0;
    return answer.answer;
}

static uint8_t started(uint32_t project, uint32_t issue) {
    run_project_asked ask = ask_of(project, issue);
    return asked(&ask);
}

static bool sent_set(void) {
    uint32_t len = 0;
    const unsigned char *payload = order_bench_sent(RUN_PROJECT_SET, &len);
    if (payload == NULL || len != sizeof set) return false;
    memcpy(&set, payload, sizeof set);
    return set.run_id == answer.run_id;
}

static bool sent_step(void) {
    return set.step_seq == STEP && set.step_cluster == STEP + 1 && set.step_epoch == STEP + 2;
}

static void t_the_same_number_in_two_projects_runs_side_by_side(ctest_t *test) {
    CHECK(test, order_bench_open() && two_at_once());
    CHECK_EQ_U64(test, started(RUN_PROJECT_FIRST, ISSUE), RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, started(SECOND, ISSUE), RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, run_ledger_working(order_bench_ledger()), 2u);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[0].project, 0u);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[1].project, SECOND);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[1].place, RUN_PLACE_SECOND);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[1].step_limit, STEPS);
}

static void t_the_places_are_shared_by_all_projects(ctest_t *test) {
    CHECK(test, order_bench_open() && two_at_once());
    CHECK_EQ_U64(test, started(RUN_PROJECT_FIRST, ISSUE), RUN_ANSWER_TAKEN);
    CHECK(test, sent_set() && set.project == RUN_PROJECT_FIRST && set.person == PERSON);
    CHECK_EQ_U64(test, started(SECOND, ISSUE), RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, started(SECOND, OTHER_ISSUE), RUN_ANSWER_BUSY);
    CHECK_EQ_U64(test, started(SECOND + 1, ISSUE), RUN_ANSWER_BUSY);
}

static void t_a_second_run_of_the_same_pair_is_refused(ctest_t *test) {
    uint64_t first;
    CHECK(test, order_bench_open() && two_at_once());
    CHECK_EQ_U64(test, started(SECOND, ISSUE), RUN_ANSWER_TAKEN);
    first = answer.run_id;
    CHECK_EQ_U64(test, started(SECOND, ISSUE), RUN_ANSWER_BUSY);
    CHECK_EQ_U64(test, answer.run_id, first);
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_START, 0, ISSUE), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer) && answer.answer == RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, started(RUN_PROJECT_FIRST, ISSUE), RUN_ANSWER_BUSY);
}

static void t_the_mark_says_who_and_for_what(ctest_t *test) {
    CHECK(test, order_bench_open() && two_at_once());
    CHECK_EQ_U64(test, started(SECOND, ISSUE), RUN_ANSWER_TAKEN);
    CHECK(test, sent_set());
    CHECK(test, set.item == ITEM && set.person == PERSON && set.version == VERSION);
    CHECK(test, sent_step());
    CHECK(test, set.project == SECOND && set.starter == RUN_STARTER_SCRIPT);
    CHECK_EQ_U64(test, set.role, RUN_ROLE_BUILDING);
    CHECK_EQ_U64(test, set.program, RUN_PROGRAM_OF_SETTINGS);
    CHECK_EQ_U64(test, order_bench_kind_at(1u), RUN_PROJECT_SET);
}

static void t_the_old_ways_to_ask_write_no_mark(ctest_t *test) {
    run_start_asked start = {.call_seq = ORDER_BENCH_CALL, .issue = OTHER_ISSUE, .source = RUN_SOURCE_TOOL};
    CHECK(test, order_bench_open() && two_at_once());
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_START, 0, ISSUE), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer) && !sent_set());
    CHECK_EQ_I64(test, order_bench_start(&start), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer) && answer.answer == RUN_ANSWER_TAKEN && !sent_set());
}

static void t_other_roles_and_programs_are_refused(ctest_t *test) {
    run_project_asked ask = ask_of(SECOND, ISSUE);
    CHECK(test, order_bench_open() && two_at_once());
    ask.role = RUN_ROLE_READING;
    CHECK_EQ_U64(test, asked(&ask), RUN_ANSWER_REFUSED);
    ask.role = RUN_ROLE_BUILDING;
    ask.program = RUN_PROGRAM_OPENCODE;
    CHECK_EQ_U64(test, asked(&ask), RUN_ANSWER_REFUSED);
    CHECK_EQ_U64(test, order_bench_outputs(), 1u);
    CHECK_EQ_U64(test, order_bench_ledger()->used, 0u);
}

static void t_a_retry_stays_in_its_project(ctest_t *test) {
    static run_ledger_row failed;
    failed = (run_ledger_row){.run_id = OLDER, .issue = ISSUE, .phase = RUN_PHASE_FAILED, .project = SECOND};
    CHECK(test, order_bench_open() && order_bench_set_row(0u, &failed) && two_at_once());
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_START, 0, ISSUE), EVTEST_OK);
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_RETRY, OLDER, 0), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer) && answer.answer == RUN_ANSWER_TAKEN && sent_set());
    CHECK_EQ_U64(test, set.project, SECOND);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[2].project, SECOND);
}

static const char patch_data[] = "diff --1\n";

static void t_a_follow_up_stays_in_its_project(ctest_t *test) {
    static run_ledger_row ready;
    run_again_asked again = {.call_seq = ORDER_BENCH_CALL, .run_id = OLDER, .note_bytes = 1u, .source = RUN_SOURCE_TOOL};
    ready = (run_ledger_row){.run_id = OLDER, .issue = ISSUE, .phase = RUN_PHASE_READY, .verdict = RUN_PATCH_GOOD,
                             .project = SECOND, .patch_bytes = sizeof patch_data - 1u};
    memset(ready.patch, 'p', sizeof ready.patch);
    memset(again.patch, 'p', sizeof again.patch);
    CHECK(test, order_bench_open() && order_bench_set_row(0u, &ready) && two_at_once());
    CHECK(test, order_bench_store(ready.patch, patch_data, sizeof patch_data - 1u));
    CHECK_EQ_I64(test, order_bench_verb(RUN_VERB_START, 0, ISSUE), EVTEST_OK);
    CHECK_EQ_I64(test, order_bench_again(&again, "n", 1u), EVTEST_OK);
    CHECK(test, order_bench_answer(&answer) && answer.answer == RUN_ANSWER_TAKEN && sent_set());
    CHECK_EQ_U64(test, set.project, SECOND);
    CHECK_EQ_U64(test, order_bench_ledger()->rows[2].project, SECOND);
}

static void t_a_title_from_the_list_belongs_to_project_one(ctest_t *test) {
    static run_ledger_row row;
    core_str_t list = core_str_from_cstr("12\tSay it\n");
    row = (run_ledger_row){.issue = ISSUE};
    CHECK(test, run_ledger_title(&row, list).len > 0u);
    row.project = SECOND;
    CHECK_EQ_U64(test, run_ledger_title(&row, list).len, 0u);
}

CTEST_SUITE("run_order_project",
            {"the_same_number_in_two_projects_runs_side_by_side", t_the_same_number_in_two_projects_runs_side_by_side},
            {"the_places_are_shared_by_all_projects", t_the_places_are_shared_by_all_projects},
            {"a_second_run_of_the_same_pair_is_refused", t_a_second_run_of_the_same_pair_is_refused},
            {"the_mark_says_who_and_for_what", t_the_mark_says_who_and_for_what},
            {"the_old_ways_to_ask_write_no_mark", t_the_old_ways_to_ask_write_no_mark},
            {"other_roles_and_programs_are_refused", t_other_roles_and_programs_are_refused},
            {"a_retry_stays_in_its_project", t_a_retry_stays_in_its_project},
            {"a_follow_up_stays_in_its_project", t_a_follow_up_stays_in_its_project},
            {"a_title_from_the_list_belongs_to_project_one", t_a_title_from_the_list_belongs_to_project_one})
