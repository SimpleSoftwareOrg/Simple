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
    CHECK(test, says_part(run_screen_say_spent, ", the agent stopped (the model's limit is reached)"));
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

static run_ledger_row *open_cut_off(uint32_t rows) {
    run_ledger_row *first = look_kit_open(RUN_PHASE_READY);
    first->cause = RUN_AGENT_CAUSE_LOST;
    first->outcome = RUN_AGENT_CRASHED;
    first->patch_bytes = LOOK_KIT_BYTES;
    first->patch[0] = 1;
    look_kit_ledger.used = rows;
    for (uint32_t index = 1; index < rows; index++) {
        first[index] = first[0];
        first[index].run_id = LOOK_KIT_RUN + index;
    }
    look_kit_view.run_id = LOOK_KIT_RUN + rows - 1u;
    return first;
}

static bool offers(const char *part) {
    return look_kit_emits() && look_kit_has(part);
}

static void t_the_card_of_a_cut_off_run_has_no_discard_at_once(ctest_t *test) {
    (void)open_cut_off(1);
    CHECK(test, offers("[\"run_show\",\"run_retry\",\"run_drop\"]"));
    CHECK(test, !look_kit_has("\"run_discard\"]"));
}

static void t_an_earlier_cut_off_run_is_discarded_from_its_patch(ctest_t *test) {
    (void)open_cut_off(3);
    CHECK(test, offers("\"publish\":[],\"drop\":[{\"id\":\"1000\"}],\"discard\":[],"));
    CHECK(test, !look_kit_has("\"discard\":[{"));
}

static void t_an_earlier_cut_off_run_is_listed_before_a_failed_one(ctest_t *test) {
    run_ledger_row *rows = open_cut_off(3);
    rows[1].phase = RUN_PHASE_FAILED;
    CHECK(test, offers("\"earlier\":[{\"id\":\"1000\""));
}

static void t_the_patch_page_of_a_cut_off_run_discards_but_does_not_publish(ctest_t *test) {
    (void)open_cut_off(1);
    (void)look_kit_patch(0, 1);
    CHECK(test, offers("\"run_log_area\",\"patch_low\"]") && look_kit_has("\"patch_open\",\"patch_close\"]"));
    look_kit_ledger.rows[0].tries = RUN_TRIES_MAX;
    CHECK(test, offers("\"run_log_area\",\"patch_low\"]") && !look_kit_has("\"patch_open\",\"patch_close\"]"));
    CHECK(test, look_kit_has("\"children\":[\"patch_discard\"]"));
}

static void t_a_cut_off_run_names_another_try_while_it_can_have_one(ctest_t *test) {
    run_ledger_row *row = open_cut_off(1);
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.answer = RUN_ANSWER_WRONG_STATE;
    look_kit_view.refused_run = row->run_id;
    CHECK(test, said(run_screen_say_answer, "Publish was refused: the agent was cut off, so its work may be half done."
                                            " Try again with a note, retry or discard it."));
    row[1] = row[0];
    row[1].run_id = LOOK_KIT_RUN + 1u;
    row[1].parent = LOOK_KIT_RUN;
    row[1].phase = RUN_PHASE_RUNNING;
    look_kit_ledger.used = 2;
    CHECK(test, said(run_screen_say_answer, "Publish was refused: the agent was cut off, so its work may be half done."
                                            " Retry or discard it."));
}

static void t_the_patch_page_of_a_cut_off_run_says_why_publish_is_off(ctest_t *test) {
    (void)open_cut_off(1);
    (void)look_kit_patch(0, 2);
    CHECK(test, offers("\"note\":\"Publish is off: the agent was cut off, so its work may be half done.\""));
    CHECK(test, look_kit_has("Part 1 of 2.\"") && look_kit_has("\"patch_facts\",\"patch_note\",") && !look_kit_has("Publish needs all"));
    look_kit_view.patch.what = RUN_SHOW_SAID;
    CHECK(test, look_kit_emits() && !look_kit_has("Publish is off: the agent was cut off, so its work may be half done.\",\"back\""));
}

static void t_a_run_whose_agent_never_started_says_so_on_every_side(ctest_t *test) {
    run_ledger_row *row = open_cut_off(1);
    row->cause = RUN_AGENT_CAUSE_REFUSED;
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.answer = RUN_ANSWER_WRONG_STATE;
    look_kit_view.refused_run = row->run_id;
    CHECK(test, said(run_screen_say_answer, "Publish was refused: the agent did not start. Try again with a note, retry or discard it."));
    row->tries = RUN_TRIES_MAX;
    CHECK(test, said(run_screen_say_answer, "Publish was refused: the agent did not start. Retry or discard it."));
    (void)look_kit_patch(0, 1);
    CHECK(test, offers("\"note\":\"Publish is off: the agent did not start.\""));
}

static void t_a_refused_discard_does_not_say_publish(ctest_t *test) {
    const run_ledger_row *row = open_cut_off(1);
    look_kit_view.verb = RUN_VERB_DISCARD;
    look_kit_view.answer = RUN_ANSWER_UNREAD;
    look_kit_view.refused_run = row->run_id;
    CHECK(test, said(run_screen_say_answer, "Discard was refused: its patch was only just opened, or is not open."
                                            " Look at it and press again."));
}

enum { PARENT_RUN = 990 };

static run_ledger_row *failed_follow_up(void) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_FAILED);
    run_ledger_row *parent = &look_kit_ledger.rows[0];
    row->stage = RUN_STAGE_BRIEF;
    row->reason = RUN_BRIEF_WHY_SECRET;
    row->parent = PARENT_RUN;
    look_kit_ledger.rows[1] = *row;
    *parent = (run_ledger_row){.run_id = PARENT_RUN, .issue = LOOK_KIT_ISSUE, .phase = RUN_PHASE_READY, .patch_bytes = LOOK_KIT_BYTES};
    memset(parent->patch, LOOK_KIT_FILL, sizeof parent->patch);
    look_kit_ledger.used = 2;
    return &look_kit_ledger.rows[1];
}

static bool says_without_note(bool again) {
    return says_part(run_screen_say_why, " Retry starts from scratch, without the note. ")
        && says_part(run_screen_say_why, "Discard removes the files of this run.")
        && says_part(run_screen_say_why, " To send it again without the key, open the patch of run 990. ") == again
        && says_part(run_screen_say_why, "To send it again") == again
        && !says_part(run_screen_say_why, "starts the issue again");
}

static void t_a_failed_follow_up_says_that_retry_drops_the_note(ctest_t *test) {
    (void)failed_follow_up();
    CHECK(test, says_without_note(true));
}

static void t_only_a_refused_key_is_named_as_to_leave_out(ctest_t *test) {
    failed_follow_up()->reason = RUN_BRIEF_WHY_UNCHECKED;
    CHECK(test, says_part(run_screen_say_why, " To send it again, open the patch of run 990. "));
    CHECK(test, !says_part(run_screen_say_why, "without the key"));
    failed_follow_up()->stage = RUN_STAGE_CLONE;
    CHECK(test, says_part(run_screen_say_why, " To send it again, open the patch of run 990. "));
}

static void t_the_patch_is_not_named_when_a_note_would_fail_the_same_way(ctest_t *test) {
    static const uint8_t same[] = {RUN_CLONE_WHY_STORE, RUN_CLONE_WHY_CONTENT, RUN_CLONE_WHY_DIFFERENT};
    for (size_t index = 0; index < sizeof same; index++) {
        run_ledger_row *row = failed_follow_up();
        row->stage = RUN_STAGE_CLONE;
        row->reason = same[index];
        CHECK(test, says_without_note(false));
    }
}

static void t_the_patch_is_named_only_while_it_can_be_continued(ctest_t *test) {
    (void)failed_follow_up();
    look_kit_ledger.rows[0].tries = RUN_TRIES_MAX;
    CHECK(test, says_without_note(false));
    (void)failed_follow_up();
    look_kit_ledger.rows[0].phase = RUN_PHASE_PUBLISHED;
    CHECK(test, says_without_note(false));
    (void)failed_follow_up();
    look_kit_ledger.rows[0].phase = RUN_PHASE_DISCARDED;
    CHECK(test, says_without_note(false));
    (void)failed_follow_up();
    look_kit_ledger.rows[0].run_id = PARENT_RUN - 1;
    CHECK(test, says_without_note(false));
}

static void t_a_failed_run_that_followed_nothing_says_what_it_said(ctest_t *test) {
    failed_follow_up()->parent = 0;
    CHECK(test, says_part(run_screen_say_why, " Retry starts the issue again, Discard removes the files of this run."));
    CHECK(test, !says_part(run_screen_say_why, "without the note"));
}

CTEST_SUITE("run_unfinished",
            {"the_patch_is_not_named_when_a_note_would_fail_the_same_way", t_the_patch_is_not_named_when_a_note_would_fail_the_same_way},
            {"only_a_refused_key_is_named_as_to_leave_out", t_only_a_refused_key_is_named_as_to_leave_out},
            {"a_failed_follow_up_says_that_retry_drops_the_note", t_a_failed_follow_up_says_that_retry_drops_the_note},
            {"the_patch_is_named_only_while_it_can_be_continued", t_the_patch_is_named_only_while_it_can_be_continued},
            {"a_failed_run_that_followed_nothing_says_what_it_said", t_a_failed_run_that_followed_nothing_says_what_it_said},
            {"a_run_whose_agent_never_started_says_so_on_every_side", t_a_run_whose_agent_never_started_says_so_on_every_side},
            {"the_card_of_a_cut_off_run_has_no_discard_at_once", t_the_card_of_a_cut_off_run_has_no_discard_at_once},
            {"an_earlier_cut_off_run_is_discarded_from_its_patch", t_an_earlier_cut_off_run_is_discarded_from_its_patch},
            {"an_earlier_cut_off_run_is_listed_before_a_failed_one", t_an_earlier_cut_off_run_is_listed_before_a_failed_one},
            {"the_patch_page_of_a_cut_off_run_discards_but_does_not_publish",
             t_the_patch_page_of_a_cut_off_run_discards_but_does_not_publish},
            {"a_cut_off_run_names_another_try_while_it_can_have_one", t_a_cut_off_run_names_another_try_while_it_can_have_one},
            {"the_patch_page_says_why_publish_is_off", t_the_patch_page_of_a_cut_off_run_says_why_publish_is_off},
            {"a_refused_discard_does_not_say_publish", t_a_refused_discard_does_not_say_publish},
            {"a_ready_run_says_that_its_agent_did_not_finish", t_a_ready_run_says_that_its_agent_did_not_finish},
            {"a_cut_off_run_says_why_it_is_not_published", t_a_cut_off_run_says_why_it_is_not_published})
