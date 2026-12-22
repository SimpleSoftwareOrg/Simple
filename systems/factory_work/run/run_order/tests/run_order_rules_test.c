#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_order/run_order.h"

enum { PHASES = 10, NEW = 900, ROW = 100, ISSUE = 7 };

static run_ledger_book book;

static void one_row(uint8_t phase, bool based) {
    memset(&book, 0, sizeof book);
    book.used = 1;
    book.rows[0].run_id = ROW;
    book.rows[0].issue = ISSUE;
    book.rows[0].phase = phase;
    if (based) memset(book.rows[0].base, 'a', sizeof book.rows[0].base);
}

static uint8_t answer_of(uint8_t verb, uint64_t run_id, uint32_t issue) {
    run_asked asked = {.run_id = run_id, .issue = issue, .verb = verb, .source = RUN_SOURCE_SCREEN};
    return run_order_choose(&book, &asked, NEW).answer;
}

static void t_every_verb_in_every_phase(ctest_t *test) {
    static const char *const want[] = {"", "-222111111", "-114444444", "-444144444", "-444141144", "-444141141"};
    for (uint8_t phase = 1; phase < PHASES; phase++) {
        one_row(phase, true);
        for (uint8_t verb = RUN_VERB_START; verb <= RUN_VERB_RETRY; verb++) {
            CHECK_EQ_I64(test, answer_of(verb, ROW, ISSUE) + '0', want[verb][phase]);
        }
        CHECK_EQ_U64(test, answer_of(RUN_VERB_ISSUES, 0, 0), RUN_ANSWER_TAKEN);
    }
}

static void t_a_start_checks_issue_wall_and_live_run(ctest_t *test) {
    run_asked asked = {.issue = ISSUE, .wall_limit_ms = RUN_ASKED_WALL_MAX_MS + 1, .verb = RUN_VERB_START};
    memset(&book, 0, sizeof book);
    CHECK_EQ_U64(test, answer_of(RUN_VERB_START, 0, 0), RUN_ANSWER_BAD_ISSUE);
    CHECK_EQ_U64(test, answer_of(RUN_VERB_START, 0, 100000000u), RUN_ANSWER_BAD_ISSUE);
    CHECK_EQ_U64(test, answer_of(RUN_VERB_START, 0, 99999999u), RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).answer, RUN_ANSWER_REFUSED);
    asked.wall_limit_ms = 0;
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).wall_limit_ms, RUN_ASKED_WALL_DEFAULT_MS);
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).run_id, NEW);
    one_row(RUN_PHASE_RUNNING, true);
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).answer, RUN_ANSWER_BUSY);
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).run_id, ROW);
    CHECK_EQ_U64(test, run_order_choose(NULL, &asked, NEW).answer, RUN_ANSWER_TAKEN);
}

static void t_the_newest_or_the_named_run_is_taken(ctest_t *test) {
    run_asked asked = {.verb = RUN_VERB_RETRY};
    one_row(RUN_PHASE_FAILED, true);
    book.used = 2;
    book.rows[1] = book.rows[0];
    book.rows[1].run_id = ROW + 1;
    book.rows[1].issue = ISSUE + 1;
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).issue, ISSUE + 1);
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).run_id, NEW);
    asked.run_id = ROW;
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).issue, ISSUE);
    asked.verb = RUN_VERB_DISCARD;
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).run_id, ROW);
    asked.run_id = ROW + 2;
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).answer, RUN_ANSWER_UNKNOWN_RUN);
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).run_id, ROW + 2);
    book.rows[1].phase = RUN_PHASE_PREPARING;
    asked = (run_asked){.run_id = ROW, .verb = RUN_VERB_RETRY};
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).answer, RUN_ANSWER_BUSY);
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).run_id, ROW + 1);
    memset(&book, 0, sizeof book);
    asked.run_id = 0;
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).answer, RUN_ANSWER_UNKNOWN_RUN);
}

static void two_rows(uint8_t first, uint8_t second, uint32_t limit) {
    one_row(first, true);
    book.limit = limit;
    book.used = 2;
    book.rows[1] = book.rows[0];
    book.rows[1].run_id = ROW + 1;
    book.rows[1].issue = ISSUE + 1;
    book.rows[1].phase = second;
}

static void busy_with(ctest_t *test, uint8_t verb, uint32_t issue, uint64_t run_id) {
    run_asked asked = {.issue = issue, .verb = verb, .source = RUN_SOURCE_SCREEN};
    run_order_choice choice = run_order_choose(&book, &asked, NEW);
    CHECK_EQ_U64(test, choice.answer, RUN_ANSWER_BUSY);
    CHECK_EQ_U64(test, choice.run_id, run_id);
}

static void t_two_runs_start_when_two_may(ctest_t *test) {
    memset(&book, 0, sizeof book);
    book.limit = 2;
    CHECK_EQ_U64(test, answer_of(RUN_VERB_START, 0, ISSUE), RUN_ANSWER_TAKEN);
    two_rows(RUN_PHASE_RUNNING, RUN_PHASE_FAILED, 2);
    CHECK_EQ_U64(test, answer_of(RUN_VERB_START, 0, ISSUE + 2), RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, answer_of(RUN_VERB_RETRY, ROW + 1, 0), RUN_ANSWER_TAKEN);
    two_rows(RUN_PHASE_HARVESTING, RUN_PHASE_RUNNING, 2);
    busy_with(test, RUN_VERB_START, ISSUE + 2, ROW + 1);
}

static void t_one_issue_never_runs_twice_at_once(ctest_t *test) {
    two_rows(RUN_PHASE_HARVESTING, RUN_PHASE_FAILED, 2);
    busy_with(test, RUN_VERB_START, ISSUE, ROW);
    book.rows[1].issue = ISSUE;
    CHECK_EQ_U64(test, answer_of(RUN_VERB_RETRY, ROW + 1, 0), RUN_ANSWER_BUSY);
    two_rows(RUN_PHASE_PREPARING, RUN_PHASE_RUNNING, 2);
    busy_with(test, RUN_VERB_START, ISSUE, ROW);
}

static void t_a_lowered_limit_starts_nothing_beside_two(ctest_t *test) {
    two_rows(RUN_PHASE_RUNNING, RUN_PHASE_RUNNING, 1);
    busy_with(test, RUN_VERB_START, ISSUE + 2, ROW + 1);
    CHECK_EQ_U64(test, answer_of(RUN_VERB_STOP, ROW, 0), RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, answer_of(RUN_VERB_STOP, ROW + 1, 0), RUN_ANSWER_TAKEN);
}

static void t_a_call_between_two_working_runs_must_name_one(ctest_t *test) {
    two_rows(RUN_PHASE_RUNNING, RUN_PHASE_PREPARING, 2);
    for (uint8_t verb = RUN_VERB_STOP; verb <= RUN_VERB_RETRY; verb++) {
        run_asked asked = {.verb = verb, .source = RUN_SOURCE_TOOL};
        CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).answer, RUN_ANSWER_UNKNOWN_RUN);
        CHECK(test, run_order_choose(&book, &asked, NEW).row == NULL);
    }
}

static void t_a_press_must_name_its_run(ctest_t *test) {
    run_asked asked = {.verb = RUN_VERB_PUBLISH, .source = RUN_SOURCE_SCREEN};
    one_row(RUN_PHASE_READY, true);
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).answer, RUN_ANSWER_UNKNOWN_RUN);
    CHECK(test, run_order_choose(&book, &asked, NEW).row == NULL);
    asked.verb = RUN_VERB_RETRY;
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).answer, RUN_ANSWER_UNKNOWN_RUN);
    asked.source = RUN_SOURCE_TOOL;
    CHECK_EQ_U64(test, run_order_choose(&book, &asked, NEW).answer, RUN_ANSWER_TAKEN);
}

static void t_a_stop_is_taken_while_preparing(ctest_t *test) {
    one_row(RUN_PHASE_PREPARING, false);
    CHECK_EQ_U64(test, answer_of(RUN_VERB_STOP, ROW, 0), RUN_ANSWER_TAKEN);
    one_row(RUN_PHASE_READY, true);
    book.rows[0].verdict = RUN_PATCH_DENIED_PATH;
    CHECK_EQ_U64(test, answer_of(RUN_VERB_PUBLISH, ROW, 0), RUN_ANSWER_WRONG_STATE);
}

CTEST_SUITE("run_order_rules",
            {"every_verb_in_every_phase", t_every_verb_in_every_phase},
            {"a_start_checks_issue_wall_and_live_run", t_a_start_checks_issue_wall_and_live_run},
            {"the_newest_or_the_named_run_is_taken", t_the_newest_or_the_named_run_is_taken},
            {"two_runs_start_when_two_may", t_two_runs_start_when_two_may},
            {"one_issue_never_runs_twice_at_once", t_one_issue_never_runs_twice_at_once},
            {"a_lowered_limit_starts_nothing_beside_two", t_a_lowered_limit_starts_nothing_beside_two},
            {"a_call_between_two_working_runs_must_name_one", t_a_call_between_two_working_runs_must_name_one},
            {"a_press_must_name_its_run", t_a_press_must_name_its_run},
            {"a_stop_is_taken_while_preparing", t_a_stop_is_taken_while_preparing})
