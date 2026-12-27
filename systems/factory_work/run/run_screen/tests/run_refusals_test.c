#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/run_say/run_say.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { WORDS_BYTES = 512, OTHER = 2000 };

static char room[WORDS_BYTES];

static const char *words(void) {
    core_buf_t out;
    (void)core_buf_init(&out, room, sizeof room);
    run_screen_say_answer(&out, &look_kit_sight);
    return core_buf_cstr(&out);
}

static const char *refused(uint8_t verb, uint8_t answer, uint8_t again) {
    look_kit_view.verb = verb;
    look_kit_view.answer = answer;
    look_kit_view.again = again;
    look_kit_view.refused_run = LOOK_KIT_RUN;
    look_kit_view.again_run = LOOK_KIT_RUN;
    look_kit_view.refused_issue = LOOK_KIT_ISSUE;
    return words();
}

static const char *again(uint8_t answer) {
    return refused(RUN_VERB_RETRY, answer, RUN_SCREEN_AGAIN_ANSWERED);
}

static void t_a_refused_note_has_its_own_words(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_READY);
    CHECK_EQ_STR(test, again(RUN_ANSWER_TRIES), "Trying again from run 1000 was refused: this is the third try in a row. Start the issue again.");
    CHECK_EQ_STR(test, again(RUN_ANSWER_GONE), "Trying again from run 1000 was refused: its patch is no longer stored. Start the issue again.");
    CHECK_EQ_STR(test, again(RUN_ANSWER_UNREAD), "Trying again from run 1000 was refused: the page had just changed. Press again.");
    CHECK_EQ_STR(test, again(RUN_ANSWER_WRONG_STATE), "Trying again from run 1000 was refused: it has no good patch to go on from, or it has changed. "
                                                      "Look at the run again.");
    CHECK_EQ_STR(test, again(RUN_ANSWER_TAKEN), "");
}

static void t_a_refused_note_names_the_run_in_the_way(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_RUNNING);
    CHECK_EQ_STR(test, again(RUN_ANSWER_BUSY), "Trying again from run 1000 was refused: issue #576 is being worked on already.");
    look_kit_view.refused_run = OTHER;
    CHECK_EQ_STR(test, words(), "Trying again from run 1000 was refused: issue #576 is being worked on already.");
}

static void t_a_retry_keeps_its_words(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_READY);
    CHECK_EQ_STR(test, refused(RUN_VERB_RETRY, RUN_ANSWER_WRONG_STATE, RUN_SCREEN_AGAIN_NONE),
                 "Retry was refused: that run is not in a state for it any more.");
    CHECK_EQ_STR(test, refused(RUN_VERB_RETRY, RUN_ANSWER_UNREAD, RUN_SCREEN_AGAIN_ASKED), "Retry was refused: the page had just changed. Press again.");
}

static void t_a_publish_names_the_run_that_goes_on(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_RUNNING);
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.answer = RUN_ANSWER_BUSY;
    look_kit_view.refused_run = OTHER;
    look_kit_view.refused_issue = LOOK_KIT_ISSUE;
    CHECK_EQ_STR(test, words(), "Publish was refused: run 2000 is continuing this patch. Wait for it, or stop it first.");
}

static void t_a_publish_after_a_published_successor_says_so(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    row->verdict = RUN_PATCH_GOOD;
    look_kit_ledger.used = 2;
    look_kit_ledger.rows[1] = *row;
    look_kit_ledger.rows[1].run_id = OTHER;
    look_kit_ledger.rows[1].parent = row->run_id;
    look_kit_ledger.rows[1].pull = 7;
    CHECK_EQ_STR(test, refused(RUN_VERB_PUBLISH, RUN_ANSWER_WRONG_STATE, RUN_SCREEN_AGAIN_NONE),
                 "Publish was refused: run 2000, which went on from it, is published.");
}

static void t_a_publish_while_a_successor_publishes_says_so(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    look_kit_ledger.used = 2;
    look_kit_ledger.rows[1] = *row;
    look_kit_ledger.rows[1].run_id = OTHER;
    look_kit_ledger.rows[1].parent = row->run_id;
    look_kit_ledger.rows[1].phase = RUN_PHASE_PUBLISHING;
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.answer = RUN_ANSWER_BUSY;
    look_kit_view.refused_run = OTHER;
    CHECK_EQ_STR(test, words(), "Publish was refused: run 2000, which went on from it, is publishing.");
}

static size_t longest_of(uint8_t verb, uint8_t mark) {
    size_t most = 0;
    for (uint8_t answer = RUN_ANSWER_TAKEN; answer <= RUN_ANSWER_GONE; answer++) {
        size_t bytes = strlen(refused(verb, answer, mark));
        most = bytes > most ? bytes : most;
    }
    return most;
}

static void t_no_new_refusal_is_longer_than_a_discard(ctest_t *test) {
    look_kit_open(RUN_PHASE_READY)->verdict = RUN_PATCH_GOOD;
    size_t most = strlen(refused(RUN_VERB_DISCARD, RUN_ANSWER_UNREAD, RUN_SCREEN_AGAIN_NONE));
    CHECK(test, longest_of(RUN_VERB_RETRY, RUN_SCREEN_AGAIN_ANSWERED) <= most);
    CHECK(test, longest_of(RUN_VERB_PUBLISH, RUN_SCREEN_AGAIN_NONE) <= most);
}

static void t_a_note_for_an_ended_pull_request_says_so(ctest_t *test) {
    static const uint8_t phases[] = {RUN_PHASE_PUBLISHED, RUN_PHASE_DISCARDING, RUN_PHASE_DISCARDED};
    for (uint32_t index = 0; index < sizeof phases; index++) {
        look_kit_open(phases[index])->pull_state = RUN_PULL_MERGED;
        CHECK_EQ_STR(test, again(RUN_ANSWER_WRONG_STATE), "Trying again from run 1000 was refused: its pull request is merged.");
        look_kit_open(phases[index])->pull_state = RUN_PULL_CLOSED;
        CHECK_EQ_STR(test, again(RUN_ANSWER_WRONG_STATE), "Trying again from run 1000 was refused: its pull request is closed.");
    }
}

CTEST_SUITE("run_refusals",
            {"a_refused_note_has_its_own_words", t_a_refused_note_has_its_own_words},
            {"a_refused_note_names_the_run_in_the_way", t_a_refused_note_names_the_run_in_the_way},
            {"a_note_for_an_ended_pull_request_says_so", t_a_note_for_an_ended_pull_request_says_so},
            {"a_retry_keeps_its_words", t_a_retry_keeps_its_words},
            {"a_publish_names_the_run_that_goes_on", t_a_publish_names_the_run_that_goes_on},
            {"a_publish_after_a_published_successor_says_so", t_a_publish_after_a_published_successor_says_so},
            {"a_publish_while_a_successor_publishes_says_so", t_a_publish_while_a_successor_publishes_says_so},
            {"no_new_refusal_is_longer_than_a_discard", t_no_new_refusal_is_longer_than_a_discard})
