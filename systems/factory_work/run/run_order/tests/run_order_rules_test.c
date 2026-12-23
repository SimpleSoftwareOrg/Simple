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

static run_order_choice chosen(const run_ledger_book *held, const run_asked *asked) {
    run_order_ask ask = run_order_of_asked(asked);
    return run_order_choose(held, &ask, NEW);
}

static run_order_choice started(uint32_t wall_limit_ms, uint16_t steps, uint8_t given) {
    run_start_asked start = {.issue = ISSUE, .wall_limit_ms = wall_limit_ms, .steps = steps, .given = given, .source = RUN_SOURCE_SCREEN};
    run_order_ask ask = run_order_of_start(&start);
    memset(&book, 0, sizeof book);
    return run_order_choose(&book, &ask, NEW);
}

static uint8_t answer_of(uint8_t verb, uint64_t run_id, uint32_t issue) {
    run_asked asked = {.run_id = run_id, .issue = issue, .verb = verb, .source = RUN_SOURCE_SCREEN};
    return chosen(&book, &asked).answer;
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
    CHECK_EQ_U64(test, chosen(&book, &asked).answer, RUN_ANSWER_BAD_LIMIT);
    asked.wall_limit_ms = 0;
    CHECK_EQ_U64(test, chosen(&book, &asked).wall_limit_ms, RUN_ASKED_WALL_DEFAULT_MS);
    CHECK_EQ_U64(test, chosen(&book, &asked).run_id, NEW);
    one_row(RUN_PHASE_RUNNING, true);
    CHECK_EQ_U64(test, chosen(&book, &asked).answer, RUN_ANSWER_BUSY);
    CHECK_EQ_U64(test, chosen(&book, &asked).run_id, ROW);
    CHECK_EQ_U64(test, chosen(NULL, &asked).answer, RUN_ANSWER_TAKEN);
}

static void t_the_newest_or_the_named_run_is_taken(ctest_t *test) {
    run_asked asked = {.verb = RUN_VERB_RETRY};
    one_row(RUN_PHASE_FAILED, true);
    book.used = 2;
    book.rows[1] = book.rows[0];
    book.rows[1].run_id = ROW + 1;
    book.rows[1].issue = ISSUE + 1;
    CHECK_EQ_U64(test, chosen(&book, &asked).issue, ISSUE + 1);
    CHECK_EQ_U64(test, chosen(&book, &asked).run_id, NEW);
    asked.run_id = ROW;
    CHECK_EQ_U64(test, chosen(&book, &asked).issue, ISSUE);
    asked.verb = RUN_VERB_DISCARD;
    CHECK_EQ_U64(test, chosen(&book, &asked).run_id, ROW);
    asked.run_id = ROW + 2;
    CHECK_EQ_U64(test, chosen(&book, &asked).answer, RUN_ANSWER_UNKNOWN_RUN);
    CHECK_EQ_U64(test, chosen(&book, &asked).run_id, ROW + 2);
    book.rows[1].phase = RUN_PHASE_PREPARING;
    asked = (run_asked){.run_id = ROW, .verb = RUN_VERB_RETRY};
    CHECK_EQ_U64(test, chosen(&book, &asked).answer, RUN_ANSWER_BUSY);
    CHECK_EQ_U64(test, chosen(&book, &asked).run_id, ROW + 1);
    memset(&book, 0, sizeof book);
    asked.run_id = 0;
    CHECK_EQ_U64(test, chosen(&book, &asked).answer, RUN_ANSWER_UNKNOWN_RUN);
}

static void t_a_press_must_name_its_run(ctest_t *test) {
    run_asked asked = {.verb = RUN_VERB_PUBLISH, .source = RUN_SOURCE_SCREEN};
    one_row(RUN_PHASE_READY, true);
    CHECK_EQ_U64(test, chosen(&book, &asked).answer, RUN_ANSWER_UNKNOWN_RUN);
    CHECK(test, chosen(&book, &asked).row == NULL);
    asked.verb = RUN_VERB_RETRY;
    CHECK_EQ_U64(test, chosen(&book, &asked).answer, RUN_ANSWER_UNKNOWN_RUN);
    asked.source = RUN_SOURCE_TOOL;
    CHECK_EQ_U64(test, chosen(&book, &asked).answer, RUN_ANSWER_TAKEN);
}

static void t_a_stop_is_taken_while_preparing(ctest_t *test) {
    one_row(RUN_PHASE_PREPARING, false);
    CHECK_EQ_U64(test, answer_of(RUN_VERB_STOP, ROW, 0), RUN_ANSWER_TAKEN);
    one_row(RUN_PHASE_READY, true);
    book.rows[0].verdict = RUN_PATCH_DENIED_PATH;
    CHECK_EQ_U64(test, answer_of(RUN_VERB_PUBLISH, ROW, 0), RUN_ANSWER_WRONG_STATE);
}

static void t_a_limit_left_out_is_the_default(ctest_t *test) {
    run_asked old = {.issue = ISSUE, .verb = RUN_VERB_START, .source = RUN_SOURCE_SCREEN};
    CHECK_EQ_U64(test, started(0, 0, 0).answer, RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, started(0, 0, 0).wall_limit_ms, RUN_ASKED_WALL_DEFAULT_MS);
    CHECK_EQ_U64(test, started(0, 0, 0).steps, RUN_STEPS_DEFAULT);
    CHECK_EQ_U64(test, started(RUN_MINUTE_MS, 9, RUN_GIVEN_WALL).steps, RUN_STEPS_DEFAULT);
    CHECK_EQ_U64(test, started(RUN_MINUTE_MS, 9, RUN_GIVEN_STEPS).wall_limit_ms, RUN_ASKED_WALL_DEFAULT_MS);
    CHECK_EQ_U64(test, started(RUN_MINUTE_MS, 9, RUN_GIVEN_STEPS).steps, 9u);
    CHECK_EQ_U64(test, chosen(&book, &old).steps, RUN_STEPS_DEFAULT);
    old.wall_limit_ms = RUN_MINUTE_MS;
    CHECK_EQ_U64(test, chosen(&book, &old).wall_limit_ms, RUN_MINUTE_MS);
    CHECK_EQ_U64(test, chosen(&book, &old).steps, RUN_STEPS_DEFAULT);
}

static void t_a_given_limit_must_be_in_range(ctest_t *test) {
    CHECK_EQ_U64(test, started(0, 1, RUN_GIVEN_ALL).answer, RUN_ANSWER_BAD_LIMIT);
    CHECK_EQ_U64(test, started(RUN_ASKED_WALL_MAX_MS, 0, RUN_GIVEN_ALL).answer, RUN_ANSWER_BAD_LIMIT);
    CHECK_EQ_U64(test, started(RUN_ASKED_WALL_MAX_MS + 1u, 1, RUN_GIVEN_ALL).answer, RUN_ANSWER_BAD_LIMIT);
    CHECK_EQ_U64(test, started(RUN_ASKED_WALL_MAX_MS, RUN_STEPS_MAX + 1u, RUN_GIVEN_ALL).answer, RUN_ANSWER_BAD_LIMIT);
    CHECK_EQ_U64(test, started(RUN_ASKED_WALL_MAX_MS, RUN_STEPS_MAX + 1u, RUN_GIVEN_ALL).run_id, 0u);
    CHECK_EQ_U64(test, started(RUN_ASKED_WALL_MAX_MS, RUN_STEPS_MAX, RUN_GIVEN_ALL).answer, RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, started(RUN_ASKED_WALL_MAX_MS, RUN_STEPS_MAX, RUN_GIVEN_ALL).steps, RUN_STEPS_MAX);
    CHECK_EQ_U64(test, started(1, 1, RUN_GIVEN_ALL).answer, RUN_ANSWER_TAKEN);
}

static void t_a_retry_keeps_the_limits_of_the_old_run(ctest_t *test) {
    run_asked asked = {.run_id = ROW, .verb = RUN_VERB_RETRY, .source = RUN_SOURCE_SCREEN};
    one_row(RUN_PHASE_FAILED, true);
    CHECK_EQ_U64(test, chosen(&book, &asked).answer, RUN_ANSWER_TAKEN);
    CHECK_EQ_U64(test, chosen(&book, &asked).steps, RUN_STEPS_DEFAULT);
    CHECK_EQ_U64(test, chosen(&book, &asked).wall_limit_ms, RUN_ASKED_WALL_DEFAULT_MS);
    book.rows[0].step_limit = 9;
    book.rows[0].wall_limit_ms = RUN_MINUTE_MS;
    CHECK_EQ_U64(test, chosen(&book, &asked).steps, 9u);
    CHECK_EQ_U64(test, chosen(&book, &asked).wall_limit_ms, RUN_MINUTE_MS);
}

static void t_the_step_after_the_last_one_is_over(ctest_t *test) {
    one_row(RUN_PHASE_RUNNING, true);
    CHECK(test, !run_order_over(NULL, UINT32_MAX) && !run_order_over(&book.rows[0], UINT32_MAX));
    book.rows[0].step_limit = 9;
    CHECK(test, !run_order_over(&book.rows[0], 9u) && run_order_over(&book.rows[0], 10u));
    book.rows[0].halt = RUN_HALT_PERSON;
    CHECK(test, !run_order_over(&book.rows[0], 10u));
    book.rows[0].halt = RUN_HALT_STEPS;
    CHECK(test, !run_order_over(&book.rows[0], 10u));
    book.rows[0].halt = RUN_HALT_NONE;
    for (uint8_t phase = 0; phase < PHASES; phase++) {
        book.rows[0].phase = phase;
        CHECK_EQ_U64(test, run_order_over(&book.rows[0], 10u), phase == RUN_PHASE_RUNNING);
    }
}

CTEST_SUITE("run_order_rules",
            {"a_retry_keeps_the_limits_of_the_old_run", t_a_retry_keeps_the_limits_of_the_old_run},
            {"the_step_after_the_last_one_is_over", t_the_step_after_the_last_one_is_over},
            {"a_limit_left_out_is_the_default", t_a_limit_left_out_is_the_default},
            {"a_given_limit_must_be_in_range", t_a_given_limit_must_be_in_range},
            {"every_verb_in_every_phase", t_every_verb_in_every_phase},
            {"a_start_checks_issue_wall_and_live_run", t_a_start_checks_issue_wall_and_live_run},
            {"the_newest_or_the_named_run_is_taken", t_the_newest_or_the_named_run_is_taken},
            {"a_press_must_name_its_run", t_a_press_must_name_its_run},
            {"a_stop_is_taken_while_preparing", t_a_stop_is_taken_while_preparing})
