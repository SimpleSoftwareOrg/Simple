#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_issues/tests/lists_bench.h"
#include "systems/factory_work/run/steps/steps.h"

enum { SECOND = 2, THIRD = 3, SIXTH = 6 };

enum { EXIT_BAD = 1, NO_PIECES = 0, ONE_PIECE = 1 };

static const char ROWS[] = "12\tSay it\n14\tSay more\n";
static run_wanted want;
static run_project_issues answer;
static const char FEWER[] = "12\tSay it\n14\tSa";
static const char NO_LIST[] = "<html>502 bad gateway</html>\n";

static bool asks(uint32_t project) {
    return lists_bench_ask(project) == EVTEST_OK && lists_bench_kinds(RUN_WANTED) == 1u;
}

static bool opened(void) {
    return lists_bench_open() && lists_bench_start() == EVTEST_OK;
}

static uint64_t step_of(uint32_t project) {
    return lists_bench_book(project)->step_id;
}

static bool written(uint32_t project, const char *text) {
    return lists_bench_output(step_of(project), PROC_STREAM_STDOUT, text) == EVTEST_OK && evtest_output_count(lists_bench_view()) == 0u;
}

static bool listed(uint32_t project) {
    if (!written(project, ROWS) || lists_bench_exit(step_of(project), 0, ONE_PIECE) != EVTEST_OK) return false;
    return lists_bench_kinds(RUN_PROJECT_ISSUES) == 1u && lists_bench_kinds(RUN_LIST_CHECK) == 1u;
}

static bool kept(uint8_t reason) {
    const run_issues_book *book = lists_bench_book(SECOND);
    return book->count == 2u && book->reason == reason && book->asking == 0u && core_str_eq(run_issues_text(book), core_str_from_cstr(ROWS));
}

static bool answered(uint32_t project, uint8_t state) {
    return lists_bench_answer(&answer) && answer.project == project && answer.state == state;
}

static bool reads(uint32_t project) {
    return listed(project) && answered(project, RUN_LIST_READ);
}

static void t_each_answer_names_the_project_that_asked(ctest_t *test) {
    CHECK(test, opened() && asks(SECOND) && asks(THIRD));
    CHECK(test, reads(THIRD) && reads(SECOND));
    CHECK(test, asks(THIRD) && asks(SECOND));
    CHECK_EQ_I64(test, lists_bench_exit(step_of(THIRD), EXIT_BAD, NO_PIECES), EVTEST_OK);
    CHECK(test, answered(THIRD, RUN_LIST_FAILED));
    CHECK_EQ_I64(test, lists_bench_exit(step_of(SECOND), 0, NO_PIECES), EVTEST_OK);
    CHECK(test, answered(SECOND, RUN_LIST_READ));
}

static void t_what_the_program_complains_is_no_list(ctest_t *test) {
    CHECK(test, opened() && asks(SECOND) && written(SECOND, ROWS));
    CHECK_EQ_I64(test, lists_bench_output(step_of(SECOND), PROC_STREAM_STDERR, NO_LIST), EVTEST_OK);
    CHECK_EQ_I64(test, lists_bench_exit(step_of(SECOND), 0, ONE_PIECE), EVTEST_OK);
    CHECK(test, answered(SECOND, RUN_LIST_READ) && answer.count == 2u);
}

static bool fails(const char *text, int32_t code, uint32_t pieces) {
    if (!opened() || !asks(SECOND) || !listed(SECOND) || !asks(SECOND) || !written(SECOND, text)) return false;
    if (lists_bench_exit(step_of(SECOND), code, pieces) != EVTEST_OK) return false;
    return lists_bench_kinds(RUN_PROJECT_ISSUES) == 1u && answered(SECOND, RUN_LIST_FAILED);
}

static void t_output_before_a_bad_end_is_no_list(ctest_t *test) {
    CHECK(test, fails(FEWER, EXIT_BAD, ONE_PIECE) && kept(RUN_WHY_EXIT));
    CHECK_EQ_U64(test, lists_bench_kinds(RUN_LIST_CHECK), 0);
}

static void t_output_that_is_no_list_keeps_the_rows(ctest_t *test) {
    CHECK(test, fails(NO_LIST, 0, ONE_PIECE) && kept(RUN_WHY_CONTENT));
    CHECK(test, fails(FEWER, 0, ONE_PIECE + 1) && kept(RUN_WHY_OUTPUT));
}

static bool asks_again(void) {
    return opened() && asks(SECOND) && listed(SECOND) && asks(SECOND);
}

static void t_output_that_was_cut_is_no_list(ctest_t *test) {
    static const uint8_t cuts[] = {PROC_CUT_STDOUT, PROC_LOST_STDOUT};
    for (uint32_t index = 0; index < sizeof cuts; index++) {
        CHECK(test, asks_again());
        CHECK_EQ_I64(test, lists_bench_cut(step_of(SECOND), NO_PIECES, cuts[index]), EVTEST_OK);
        CHECK(test, answered(SECOND, RUN_LIST_FAILED) && kept(RUN_WHY_OUTPUT));
        CHECK(test, asks(SECOND) && written(SECOND, FEWER));
        CHECK_EQ_I64(test, lists_bench_cut(step_of(SECOND), ONE_PIECE, cuts[index]), EVTEST_OK);
        CHECK(test, answered(SECOND, RUN_LIST_FAILED) && kept(RUN_WHY_OUTPUT));
    }
}

static void t_output_that_cannot_be_opened_keeps_the_rows(ctest_t *test) {
    CHECK(test, fails(NULL, 0, ONE_PIECE) && kept(RUN_WHY_STORE));
    CHECK(test, opened() && asks(SECOND));
    CHECK_EQ_I64(test, lists_bench_exit(step_of(SECOND), 0, ONE_PIECE), EVTEST_OK);
    CHECK(test, answered(SECOND, RUN_LIST_FAILED) && answer.reason == RUN_WHY_STORE);
}

static void t_a_list_that_is_read_makes_no_room(ctest_t *test) {
    CHECK(test, opened());
    for (uint32_t project = SECOND; project < SIXTH; project++) CHECK(test, asks(project));
    CHECK_EQ_I64(test, lists_bench_ask(SIXTH), EVTEST_OK);
    CHECK_EQ_U64(test, lists_bench_kinds(RUN_WANTED), 0);
    CHECK(test, lists_bench_book(SIXTH) == NULL);
    CHECK(test, listed(SECOND) && asks(SIXTH));
    CHECK(test, lists_bench_book(SECOND) == NULL && lists_bench_book(THIRD) != NULL);
}

static void t_a_question_an_older_program_ended_is_free(ctest_t *test) {
    CHECK(test, opened() && asks(SECOND) && asks(THIRD) && listed(THIRD) && asks(THIRD));
    CHECK_EQ_I64(test, lists_bench_older_end(step_of(SECOND)), EVTEST_OK);
    CHECK_EQ_I64(test, lists_bench_older_end(step_of(THIRD)), EVTEST_OK);
    CHECK_EQ_U64(test, lists_bench_book(SECOND)->asking, 0);
    CHECK_EQ_I64(test, lists_bench_book(SECOND)->at_us, 0);
    CHECK_EQ_U64(test, lists_bench_book(THIRD)->count, 2);
    CHECK(test, asks(SECOND) && asks(THIRD) && listed(SECOND));
}

static void t_a_question_starts_the_program_of_the_project(ctest_t *test) {
    CHECK(test, opened() && asks(SECOND));
    CHECK(test, lists_bench_wanted(&want, "gh-issues-p2gh"));
    CHECK_EQ_U64(test, want.program_bytes, 12);
    CHECK_EQ_U64(test, want.cwd_bytes, 2);
    CHECK_EQ_U64(test, want.run_id, step_of(SECOND));
    CHECK_EQ_U64(test, lists_bench_book(SECOND)->asking, 1);
    CHECK(test, lists_bench_book(THIRD) == NULL);
}

static void t_the_rows_go_to_the_project_that_asked(ctest_t *test) {
    CHECK(test, opened() && asks(SECOND) && asks(THIRD));
    CHECK(test, listed(THIRD));
    CHECK_EQ_U64(test, lists_bench_book(THIRD)->count, 2);
    CHECK_EQ_U64(test, lists_bench_book(THIRD)->asking, 0);
    CHECK(test, core_str_eq(run_issues_text(lists_bench_book(THIRD)), core_str_from_cstr(ROWS)));
    CHECK_EQ_U64(test, lists_bench_book(SECOND)->count, 0);
    CHECK_EQ_U64(test, lists_bench_book(SECOND)->asking, 1);
    CHECK_EQ_I64(test, lists_bench_exit(step_of(THIRD), 0, 1), EVTEST_OK);
    CHECK_EQ_U64(test, lists_bench_kinds(RUN_PROJECT_ISSUES), 0);
}

static void t_a_second_question_waits_for_the_first(ctest_t *test) {
    uint64_t step;
    CHECK(test, opened() && asks(SECOND));
    step = step_of(SECOND);
    CHECK_EQ_I64(test, lists_bench_ask(SECOND), EVTEST_OK);
    CHECK_EQ_U64(test, lists_bench_kinds(RUN_WANTED), 0);
    CHECK_EQ_U64(test, step_of(SECOND), step);
}

static void t_a_failure_keeps_the_rows(ctest_t *test) {
    CHECK(test, opened() && asks(SECOND) && listed(SECOND) && asks(SECOND));
    CHECK_EQ_I64(test, lists_bench_exit(step_of(SECOND), 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, lists_bench_book(SECOND)->reason, RUN_WHY_EXIT);
    CHECK_EQ_U64(test, lists_bench_book(SECOND)->asking, 0);
    CHECK_EQ_U64(test, lists_bench_book(SECOND)->count, 2);
}

static void t_no_output_is_an_empty_list(ctest_t *test) {
    CHECK(test, opened() && asks(SECOND) && listed(SECOND) && asks(SECOND));
    CHECK_EQ_I64(test, lists_bench_exit(step_of(SECOND), 0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, lists_bench_book(SECOND)->count, 0);
    CHECK_EQ_U64(test, lists_bench_book(SECOND)->reason, 0);
}

static void t_every_other_end_is_said(ctest_t *test) {
    static const uint16_t kinds[] = {RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN, RUN_PROC_START_REFUSED, RUN_REFUSED, RUN_LOST};
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        CHECK(test, opened() && asks(SECOND));
        CHECK_EQ_I64(test, lists_bench_end(kinds[index], step_of(SECOND)), EVTEST_OK);
        CHECK_EQ_U64(test, lists_bench_book(SECOND)->asking, 0);
        CHECK(test, lists_bench_book(SECOND)->reason != 0u);
    }
}

static void t_the_longest_unused_list_makes_room(ctest_t *test) {
    CHECK(test, opened());
    for (uint32_t project = SECOND; project < SIXTH; project++) CHECK(test, asks(project) && listed(project));
    CHECK(test, asks(SECOND) && listed(SECOND) && asks(SIXTH));
    CHECK(test, lists_bench_book(THIRD) == NULL);
    CHECK_EQ_U64(test, lists_bench_book(SECOND)->count, 2);
    CHECK_EQ_U64(test, lists_bench_book(SIXTH)->count, 0);
}

static void t_the_log_gives_the_same_table(ctest_t *test) {
    CHECK(test, opened() && asks(SECOND) && listed(SECOND) && asks(THIRD));
    CHECK_EQ_I64(test, lists_bench_refold(), EVTEST_OK);
}

CTEST_SUITE("run_lists",
            {"a_question_starts_the_program_of_the_project", t_a_question_starts_the_program_of_the_project},
            {"the_rows_go_to_the_project_that_asked", t_the_rows_go_to_the_project_that_asked},
            {"each_answer_names_the_project_that_asked", t_each_answer_names_the_project_that_asked},
            {"what_the_program_complains_is_no_list", t_what_the_program_complains_is_no_list},
            {"output_before_a_bad_end_is_no_list", t_output_before_a_bad_end_is_no_list},
            {"output_that_is_no_list_keeps_the_rows", t_output_that_is_no_list_keeps_the_rows},
            {"a_question_an_older_program_ended_is_free", t_a_question_an_older_program_ended_is_free},
            {"output_that_was_cut_is_no_list", t_output_that_was_cut_is_no_list},
            {"output_that_cannot_be_opened_keeps_the_rows", t_output_that_cannot_be_opened_keeps_the_rows},
            {"a_list_that_is_read_makes_no_room", t_a_list_that_is_read_makes_no_room},
            {"a_second_question_waits_for_the_first", t_a_second_question_waits_for_the_first},
            {"a_failure_keeps_the_rows", t_a_failure_keeps_the_rows},
            {"no_output_is_an_empty_list", t_no_output_is_an_empty_list},
            {"every_other_end_is_said", t_every_other_end_is_said},
            {"the_longest_unused_list_makes_room", t_the_longest_unused_list_makes_room},
            {"the_log_gives_the_same_table", t_the_log_gives_the_same_table})
