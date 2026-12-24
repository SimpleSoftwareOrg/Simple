#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/run_say/run_say.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

static const char goes_on[] = "Goes on from run 990.";
static const char gone_on[] = " Goes on from run 990.";

enum { PARENT = 990, NO_WAY_OUT = 69, HOUR_FULL = 75, NO_DOCKER = 125, WORDS_BYTES = 1024 };

static const char ready_empty[] = "Publish is off: the patch is empty. Retry starts the issue again, Discard removes the files of this run.";
static const char ready_no_way[] = "The agent did not start: its way out does not answer. Run \"mvp.sh start\": it starts only what has stopped, "
                                   "other runs go on. Then press Retry. Discard removes the files of this run.";
static const char ready_hour[] = "The agent did not start: the hour's requests are used up, try again in an hour. "
                                 "Then press Retry. Discard removes the files of this run.";
static const char ready_never[] = "The agent did not start. Retry starts the issue again, Discard removes the files of this run.";
static const char follow_no_way[] = "The agent did not start: its way out does not answer. Run \"mvp.sh start\": it starts only what has stopped, "
                                    "other runs go on. Then try again with a note; Retry starts the issue from the beginning. "
                                    "Discard removes the files of this run.";
static const char follow_hour[] = "The agent did not start: the hour's requests are used up, try again in an hour. "
                                  "Then try again with a note; Retry starts the issue from the beginning. Discard removes the files of this run.";
static const char follow_never[] = "The agent did not start. Try again with a note; Retry starts the issue from the beginning. "
                                   "Discard removes the files of this run.";
static char room[WORDS_BYTES];

static bool why_is(int32_t exit_code, uint8_t cause, uint8_t verdict, const char *want) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    core_buf_t text;
    row->outcome = RUN_AGENT_FAILED;
    row->cause = cause;
    row->exit_code = exit_code;
    row->verdict = verdict;
    row->said = (run_ledger_said){.bytes = 90, .status = RUN_SAID_WHOLE};
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_why(&text, &look_kit_sight);
    return !core_buf_overflow(&text) && strcmp(core_buf_cstr(&text), want) == 0;
}

static void t_an_agent_without_its_way_out_says_what_to_do(ctest_t *test) {
    CHECK(test, why_is(NO_WAY_OUT, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_no_way));
}

static void t_an_agent_after_a_full_hour_says_when_to_try_again(ctest_t *test) {
    CHECK(test, why_is(HOUR_FULL, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_hour));
    CHECK(test, why_is(HOUR_FULL - 1, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(HOUR_FULL + 1, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(HOUR_FULL, RUN_AGENT_CAUSE_STOPPED, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(HOUR_FULL, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_GOOD, ready_hour));
}

static bool state_is(uint8_t cause, int32_t exit_code, uint8_t verdict, const char *want) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    core_buf_t text;
    row->outcome = RUN_AGENT_CRASHED;
    row->cause = cause;
    row->exit_code = exit_code;
    row->verdict = verdict;
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_put_state(&text, row);
    return !core_buf_overflow(&text) && strcmp(core_buf_cstr(&text), want) == 0;
}

static void t_an_agent_that_never_started_is_said_to_have_not(ctest_t *test) {
    CHECK(test, why_is(0, RUN_AGENT_CAUSE_REFUSED, RUN_PATCH_EMPTY, ready_never));
    CHECK(test, why_is(0, RUN_AGENT_CAUSE_REFUSED, RUN_PATCH_GOOD, ready_never));
    CHECK(test, why_is(NO_DOCKER, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_GOOD, ready_never));
    CHECK(test, why_is(NO_WAY_OUT, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_GOOD, ready_no_way));
    CHECK(test, state_is(RUN_AGENT_CAUSE_REFUSED, 0, RUN_PATCH_GOOD, "Not finished: the agent did not start"));
    CHECK(test, state_is(RUN_AGENT_CAUSE_EXIT, HOUR_FULL, RUN_PATCH_GOOD, "Not finished: the agent did not start"));
    CHECK(test, state_is(RUN_AGENT_CAUSE_REFUSED, 0, RUN_PATCH_EMPTY, "The agent did not start"));
}

static bool follower_says(uint8_t first_byte, const char *want) {
    static run_ledger_book two;
    static run_screen_sight sight;
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    core_buf_t text;
    row->verdict = RUN_PATCH_GOOD;
    row->outcome = RUN_AGENT_SUCCESS;
    row->patch_bytes = 10;
    row->patch[0] = 1;
    two.used = 2;
    two.rows[0] = *row;
    two.rows[1] = *row;
    two.rows[1].run_id = row->run_id + 1u;
    two.rows[1].parent = row->run_id;
    two.rows[1].patch[0] = first_byte;
    sight = look_kit_sight;
    sight.ledger = &two;
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_why(&text, &sight);
    return !core_buf_overflow(&text) && strstr(core_buf_cstr(&text), want) != NULL;
}

static run_ledger_book chain;
static run_screen_sight chain_sight;

static void hold_later(uint32_t pull) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    row->verdict = RUN_PATCH_GOOD;
    row->outcome = RUN_AGENT_SUCCESS;
    chain = (run_ledger_book){.used = 3};
    for (uint32_t index = 0; index < chain.used; index++) {
        chain.rows[index] = *row;
        chain.rows[index].run_id = row->run_id + index;
        chain.rows[index].parent = index == 0u ? 0u : row->run_id + index - 1u;
    }
    chain.rows[2].pull = pull;
    chain_sight = look_kit_sight;
    chain_sight.ledger = &chain;
}

static const char *earlier_line(uint32_t pull) {
    core_buf_t text;
    hold_later(pull);
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_earlier(&text, &chain_sight, &chain.rows[0]);
    return core_buf_cstr(&text);
}

static void t_a_continued_run_says_which_run_went_on(ctest_t *test) {
    CHECK(test, strstr(earlier_line(0), ", run 1001 went on from this one") != NULL);
    CHECK(test, strstr(earlier_line(0), "is published") == NULL);
    CHECK(test, strstr(earlier_line(7), ", run 1002 went on from this one and is published") != NULL);
}

static void t_a_published_successor_ends_publishing_of_the_runs_before_it(ctest_t *test) {
    hold_later(7);
    CHECK(test, !run_ledger_may_publish(&chain, &chain.rows[0]) && !run_ledger_may_publish(&chain, &chain.rows[1]));
    hold_later(0);
    CHECK(test, run_ledger_may_publish(&chain, &chain.rows[0]));
}

static void t_a_closed_pull_request_of_a_successor_keeps_publish_off(ctest_t *test) {
    hold_later(7);
    chain.rows[2].pull_state = RUN_PULL_CLOSED;
    CHECK(test, !run_ledger_may_publish(&chain, &chain.rows[0]));
    CHECK(test, run_ledger_can(&chain.rows[0], RUN_VERB_RETRY));
}

static void t_publish_waits_while_a_successor_is_publishing(ctest_t *test) {
    hold_later(0);
    CHECK(test, run_ledger_may_publish(&chain, &chain.rows[0]));
    chain.rows[2].phase = RUN_PHASE_PUBLISHING;
    CHECK(test, !run_ledger_may_publish(&chain, &chain.rows[0]) && !run_ledger_may_publish(&chain, &chain.rows[1]));
    CHECK(test, run_ledger_publishing_after(&chain, chain.rows[0].run_id) == &chain.rows[2]);
    chain.rows[2].phase = RUN_PHASE_READY;
    CHECK(test, run_ledger_may_publish(&chain, &chain.rows[0]));
}

static void t_publish_waits_while_any_later_run_is_at_work(ctest_t *test) {
    hold_later(0);
    chain.rows[2].phase = RUN_PHASE_RUNNING;
    CHECK(test, !run_ledger_may_publish(&chain, &chain.rows[0]) && !run_ledger_may_publish(&chain, &chain.rows[1]));
    CHECK(test, run_ledger_working_after(&chain, chain.rows[0].run_id) == &chain.rows[2]);
    CHECK(test, run_ledger_went_on_from(&chain, &chain.rows[2], chain.rows[0].run_id));
    CHECK(test, !run_ledger_went_on_from(&chain, &chain.rows[0], chain.rows[2].run_id));
}

static void t_a_follow_up_that_changed_nothing_says_so(ctest_t *test) {
    CHECK(test, follower_says(1, "No change against run "));
    CHECK(test, !follower_says(2, "No change against run "));
}

static void t_any_other_end_keeps_its_words(ctest_t *test) {
    CHECK(test, why_is(NO_WAY_OUT - 1, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(NO_WAY_OUT + 1, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(NO_WAY_OUT, RUN_AGENT_CAUSE_STOPPED, RUN_PATCH_EMPTY, ready_empty));
    CHECK(test, why_is(NO_WAY_OUT - 2, RUN_AGENT_CAUSE_EXIT, RUN_PATCH_GOOD, ""));
}

static bool follow_up_is(uint32_t tries, uint8_t cause, int32_t exit_code, const char *want) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    core_buf_t text;
    row->outcome = RUN_AGENT_FAILED;
    row->cause = cause;
    row->exit_code = exit_code;
    row->verdict = RUN_PATCH_GOOD;
    row->patch_bytes = 1;
    row->patch[0] = 1;
    row->parent = PARENT;
    row->tries = tries & UINT8_MAX;
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_why(&text, &look_kit_sight);
    size_t head = strlen(want);
    const char *said = core_buf_cstr(&text);
    return !core_buf_overflow(&text) && strncmp(said, want, head) == 0 && strcmp(said + head, gone_on) == 0;
}

static void t_a_follow_up_that_never_started_keeps_its_note_in_mind(ctest_t *test) {
    CHECK(test, follow_up_is(1, RUN_AGENT_CAUSE_EXIT, NO_WAY_OUT, follow_no_way));
    CHECK(test, follow_up_is(1, RUN_AGENT_CAUSE_EXIT, HOUR_FULL, follow_hour));
    CHECK(test, follow_up_is(1, RUN_AGENT_CAUSE_REFUSED, 0, follow_never));
    CHECK(test, follow_up_is(RUN_TRIES_MAX, RUN_AGENT_CAUSE_EXIT, HOUR_FULL, ready_hour));
}

static bool parent_is_said(uint8_t phase, uint64_t parent, bool wanted) {
    core_buf_t text;
    look_kit_open(phase)->parent = parent;
    (void)core_buf_init(&text, room, sizeof room);
    run_screen_say_why(&text, &look_kit_sight);
    return !core_buf_overflow(&text) && (strstr(core_buf_cstr(&text), goes_on) != NULL) == wanted;
}

static void t_a_follow_up_names_its_parent_to_the_end(ctest_t *test) {
    CHECK(test, parent_is_said(RUN_PHASE_PREPARING, PARENT, true));
    CHECK(test, parent_is_said(RUN_PHASE_RUNNING, PARENT, true));
    CHECK(test, parent_is_said(RUN_PHASE_HARVESTING, PARENT, true));
    CHECK(test, parent_is_said(RUN_PHASE_READY, PARENT, true));
    CHECK(test, parent_is_said(RUN_PHASE_PUBLISHED, PARENT, true));
    CHECK(test, parent_is_said(RUN_PHASE_FAILED, PARENT, true));
    CHECK(test, parent_is_said(RUN_PHASE_RUNNING, 0, false));
}

CTEST_SUITE("run_why",
            {"a_follow_up_that_never_started_keeps_its_note_in_mind", t_a_follow_up_that_never_started_keeps_its_note_in_mind},
            {"a_follow_up_names_its_parent_to_the_end", t_a_follow_up_names_its_parent_to_the_end},
            {"a_continued_run_says_which_run_went_on", t_a_continued_run_says_which_run_went_on},
            {"a_published_successor_ends_publishing_of_the_runs_before_it", t_a_published_successor_ends_publishing_of_the_runs_before_it},
            {"a_closed_pull_request_of_a_successor_keeps_publish_off", t_a_closed_pull_request_of_a_successor_keeps_publish_off},
            {"publish_waits_while_a_successor_is_publishing", t_publish_waits_while_a_successor_is_publishing},
            {"publish_waits_while_any_later_run_is_at_work", t_publish_waits_while_any_later_run_is_at_work},
            {"an_agent_without_its_way_out_says_what_to_do", t_an_agent_without_its_way_out_says_what_to_do},
            {"an_agent_after_a_full_hour_says_when_to_try_again", t_an_agent_after_a_full_hour_says_when_to_try_again},
            {"an_agent_that_never_started_is_said_to_have_not", t_an_agent_that_never_started_is_said_to_have_not},
            {"a_follow_up_that_changed_nothing_says_so", t_a_follow_up_that_changed_nothing_says_so},
            {"any_other_end_keeps_its_words", t_any_other_end_keeps_its_words})
