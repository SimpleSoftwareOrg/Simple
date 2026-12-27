#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

enum { NOW_US = 1700000000, RUN = 1200 };

static char room[RUN_TOOLS_TEXT_BYTES];
static core_buf_t text;
static run_ledger_book book;

static void fresh(void) {
    (void)core_buf_init(&text, room, sizeof room);
}

static bool holds(const char *part) {
    return !core_buf_overflow(&text) && core_str_find(core_buf_str(&text), core_str_from_cstr(part)) != CORE_NPOS;
}

static run_ledger_row *ended_as(uint8_t outcome, uint8_t cause) {
    book = (run_ledger_book){.used = 1};
    book.rows[0] = (run_ledger_row){.run_id = RUN, .issue = 7, .phase = RUN_PHASE_READY, .verdict = RUN_PATCH_GOOD,
                                    .outcome = outcome, .cause = cause, .asked_us = NOW_US, .ended_us = NOW_US};
    return &book.rows[0];
}

static void t_an_unfinished_run_is_not_only_ready(ctest_t *test) {
    run_tools_row_view view = {.row = ended_as(RUN_AGENT_TIMEOUT, RUN_AGENT_CAUSE_WALL), .now_us = NOW_US};
    fresh();
    run_tools_say_run(&text, &view);
    CHECK(test, holds("\nstate: ready\nnot finished: the agent ran out of time\ntime: "));
    fresh();
    run_tools_say_runs(&text, &(run_tools_row_view){.book = &book, .now_us = NOW_US});
    CHECK(test, holds("run 1200: issue 7, ready, not finished: the agent ran out of time, "));
}

static void t_a_publish_of_a_cut_off_run_is_refused_in_words(ctest_t *test) {
    run_answered answer = {.run_id = RUN, .verb = RUN_VERB_PUBLISH, .answer = RUN_ANSWER_WRONG_STATE};
    const run_ledger_row *row = ended_as(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_KILLED);
    fresh();
    run_tools_say_answer(&text, &answer, &(run_tools_row_view){.book = &book});
    CHECK(test, holds("run 1200 is ready, but its agent was cut off, so its work may be half done: retry or discard it"));
    book.rows[0].patch_bytes = 1;
    book.rows[0].patch[0] = 1;
    fresh();
    run_tools_say_answer(&text, &answer, &(run_tools_row_view){.book = &book});
    CHECK(test, holds("so its work may be half done: try again with a note (factory_again), retry or discard it"));
    CHECK_EQ_STR(test, run_tools_unfinished_word(row), "not finished: the agent crashed");
    CHECK_EQ_STR(test, run_tools_unfinished_word(ended_as(RUN_AGENT_SUCCESS, RUN_AGENT_CAUSE_NONE)), "");
}

static void t_an_agent_that_never_started_is_said_to_have_not(ctest_t *test) {
    run_answered answer = {.run_id = RUN, .verb = RUN_VERB_PUBLISH, .answer = RUN_ANSWER_WRONG_STATE};
    const run_ledger_row *row = ended_as(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_REFUSED);
    CHECK_EQ_STR(test, run_tools_unfinished_word(row), "not finished: the agent did not start");
    fresh();
    run_tools_say_answer(&text, &answer, &(run_tools_row_view){.book = &book});
    CHECK(test, holds("run 1200 is ready, but its agent did not start: retry or discard it"));
    book.rows[0].patch_bytes = 1;
    book.rows[0].patch[0] = 1;
    fresh();
    run_tools_say_answer(&text, &answer, &(run_tools_row_view){.book = &book});
    CHECK(test, holds("but its agent did not start: try again with a note (factory_again), retry or discard it"));
    fresh();
    run_tools_say_said(&text, row);
    CHECK(test, holds("The agent did not start, so it said nothing"));
    book.rows[0].verdict = RUN_PATCH_EMPTY;
    CHECK_EQ_STR(test, run_tools_state_word(row), "the agent did not start");
}

CTEST_SUITE("run_tools_unfinished",
            {"an_agent_that_never_started_is_said_to_have_not", t_an_agent_that_never_started_is_said_to_have_not},
            {"an_unfinished_run_is_not_only_ready", t_an_unfinished_run_is_not_only_ready},
            {"a_publish_of_a_cut_off_run_is_refused_in_words", t_a_publish_of_a_cut_off_run_is_refused_in_words})
