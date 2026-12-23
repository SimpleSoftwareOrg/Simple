#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_say/run_say.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

typedef void (*say)(core_buf_t *into, const run_screen_sight *sight);

static char room[RUN_SCREEN_WORDS_MAX];

static bool said(say words, const char *want) {
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    words(&text, &look_kit_sight);
    return !core_buf_overflow(&text) && strcmp(core_buf_cstr(&text), want) == 0;
}

static bool says_part(say words, const char *part) {
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    words(&text, &look_kit_sight);
    return !core_buf_overflow(&text) && strstr(core_buf_cstr(&text), part) != NULL;
}

static bool unfinished_is(uint8_t outcome, uint8_t cause, const char *phase, const char *line) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    core_buf_t text;
    row->outcome = outcome;
    row->cause = cause;
    if (!said(run_screen_say_phase, phase)) return false;
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_earlier(&text, &look_kit_sight, row);
    return strcmp(core_buf_cstr(&text), line) == 0;
}

static void t_a_ready_run_says_that_its_agent_did_not_finish(ctest_t *test) {
    CHECK(test, unfinished_is(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_EXIT, "Not finished: the agent crashed",
                              "#576, Not finished: the agent crashed"));
    CHECK(test, unfinished_is(RUN_AGENT_TIMEOUT, RUN_AGENT_CAUSE_WALL, "Not finished: the agent ran out of time",
                              "#576, Not finished: the agent ran out of time"));
    CHECK(test, unfinished_is(RUN_AGENT_QUOTA, RUN_AGENT_CAUSE_QUOTA, "Not finished: the model's limit is reached",
                              "#576, Not finished: the model's limit is reached"));
    CHECK(test, says_part(run_screen_say_facts, ", the agent stopped (the model's limit is reached)"));
    CHECK(test, unfinished_is(RUN_AGENT_FAILED, RUN_AGENT_CAUSE_EXIT, "Not finished: the agent failed",
                              "#576, Not finished: the agent failed"));
    CHECK(test, unfinished_is(RUN_AGENT_FAILED, RUN_AGENT_CAUSE_STOPPED, "Not finished: the agent was stopped",
                              "#576, Not finished: the agent was stopped"));
    CHECK(test, unfinished_is(RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_LOST, "Not finished: the agent was cut off",
                              "#576, Not finished: the agent was cut off"));
    CHECK(test, unfinished_is(RUN_AGENT_SUCCESS, RUN_AGENT_CAUSE_NONE, "Ready", "#576, Ready"));
}

static void t_a_cut_off_run_says_why_it_is_not_published(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    row->outcome = RUN_AGENT_CRASHED;
    row->cause = RUN_AGENT_CAUSE_SIGNAL;
    CHECK(test, said(run_screen_say_why, "Publish is off: the agent was cut off, so its work may be half done."
                                         " Retry starts the issue again, Discard removes the files of this run."));
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.answer = RUN_ANSWER_WRONG_STATE;
    look_kit_view.refused_run = row->run_id;
    CHECK(test, said(run_screen_say_answer, "Publish was refused: the agent was cut off, so its work may be half done."
                                            " Retry or discard it."));
}

CTEST_SUITE("run_unfinished",
            {"a_ready_run_says_that_its_agent_did_not_finish", t_a_ready_run_says_that_its_agent_did_not_finish},
            {"a_cut_off_run_says_why_it_is_not_published", t_a_cut_off_run_says_why_it_is_not_published})
