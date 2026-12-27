#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { OLDER = 990, LATER = 2000 };

static const char OFFERED[] = "\"patch_open\",\"patch_close\"]";
static const char NOWHERE[] = "\"routes\":[\"read\",\"0-0\"]";

static run_ledger_row *open_patch(void) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    (void)look_kit_patch(0, 1);
    return row;
}

static void add_follower(uint8_t phase) {
    run_ledger_row *row = look_kit_ledger.rows;
    row[1] = row[0];
    row[1].run_id = LATER;
    row[1].parent = row[0].run_id;
    row[1].phase = phase;
    row[1].source = RUN_SOURCE_TOOL;
    look_kit_ledger.used = 2;
}

static void keep_the_parent_patch(const run_ledger_row *row) {
    look_kit_ledger.rows[1] = *row;
    look_kit_ledger.rows[1].run_id = OLDER;
    look_kit_ledger.rows[1].parent = 0;
    look_kit_ledger.used = 2;
}

static bool is_offered(const char *place) {
    if (!look_kit_emits() || !look_kit_has(OFFERED) || !look_kit_has(place) || look_kit_has(NOWHERE)) return false;
    return look_kit_has("\"patch_top\",\"run_log_area\"");
}

static bool is_not_offered(void) {
    if (!look_kit_emits() || look_kit_has(OFFERED)) return false;
    return look_kit_has("\"condition\":false");
}

static bool chain_is(const char *want) {
    if (!look_kit_emits() || !look_kit_has(want)) return false;
    return look_kit_has("\"patch_facts\",\"patch_chain\",");
}

static void t_the_button_stands_beside_a_whole_patch(ctest_t *test) {
    run_ledger_row *row = open_patch();
    CHECK(test, is_offered("\"routes\":[\"read\",\"1000-0\"]"));
    row->tries = RUN_TRIES_MAX - 1u;
    CHECK(test, is_offered("\"routes\":[\"read\",\"1000-0\"]"));
    row->tries = RUN_TRIES_MAX;
    CHECK(test, is_not_offered());
    row->tries = 0;
    add_follower(RUN_PHASE_DISCARDED);
    look_kit_view.patch.run_id = LOOK_KIT_RUN;
    CHECK(test, is_offered("\"routes\":[\"read\",\"1000-0\"]"));
}

static void t_the_button_is_away_when_nothing_can_follow(ctest_t *test) {
    run_ledger_row *row = open_patch();
    row->refused = RUN_WHY_SECRET;
    CHECK(test, is_not_offered());
    row->refused = 0;
    row->verdict = RUN_PATCH_EMPTY;
    CHECK(test, is_not_offered());
    row = open_patch();
    look_kit_view.patch.what = RUN_SHOW_SAID;
    CHECK(test, is_not_offered() && look_kit_has(NOWHERE) && look_kit_has("\"children\":[\"patch_title\",\"patch_lines\",\"run_log_area\""));
    (void)look_kit_patch(0, 0);
    look_kit_view.patch.status = RUN_SHOW_LOST;
    CHECK(test, is_not_offered());
    (void)look_kit_patch(0, 1);
    row->phase = RUN_PHASE_PUBLISHED;
    CHECK(test, is_not_offered());
}

static void t_a_working_follow_up_takes_the_buttons_away(ctest_t *test) {
    static const uint8_t working[] = {RUN_PHASE_PREPARING, RUN_PHASE_RUNNING, RUN_PHASE_HARVESTING};
    (void)open_patch();
    CHECK(test, look_kit_emits() && look_kit_has("\"publish\":true"));
    for (size_t index = 0; index < sizeof working; index++) {
        (void)open_patch();
        add_follower(working[index]);
        CHECK(test, is_not_offered() && look_kit_has("\"publish\":false"));
        CHECK(test, chain_is("\"chain\":\"Run 2000 is still at work on this patch. Wait for it, or stop it first.\""));
    }
}

static bool chain_is_empty(void) {
    return look_kit_emits() && look_kit_has("\"chain\":\"\"") && !look_kit_has("\"patch_facts\",\"patch_chain\"");
}

static void check_published_successor(ctest_t *test) {
    look_kit_ledger.rows[look_kit_ledger.used - 1u].pull = 7;
    CHECK(test, chain_is("\"chain\":\"Publish is off: run 2000, which went on from this one, is published.\""));
    CHECK(test, look_kit_has("\"publish\":false"));
}

static void t_the_page_waits_while_a_successor_is_publishing(ctest_t *test) {
    (void)open_patch();
    add_follower(RUN_PHASE_PUBLISHING);
    CHECK(test, chain_is("\"chain\":\"Run 2000, which went on from this one, is publishing.\""));
    CHECK(test, look_kit_has("\"publish\":false"));
}

static void add_a_later_one(uint8_t phase) {
    run_ledger_row *row = look_kit_ledger.rows;
    add_follower(RUN_PHASE_READY);
    row[2] = row[1];
    row[2].run_id = LATER + 1u;
    row[2].parent = LATER;
    row[2].phase = phase;
    look_kit_ledger.used = 3;
}

static void t_a_refused_publish_is_said_on_the_page_that_was_pressed(ctest_t *test) {
    (void)open_patch();
    add_a_later_one(RUN_PHASE_PUBLISHING);
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.answer = RUN_ANSWER_BUSY;
    look_kit_view.refused_run = LATER + 1u;
    CHECK(test, look_kit_emits() && look_kit_has("Publish was refused: run 2001, which went on from it, is publishing."));
    CHECK(test, look_kit_has("\"patch_words\",\"run_answer\""));
}

static void t_the_page_says_where_the_run_stands(ctest_t *test) {
    run_ledger_row *row = open_patch();
    CHECK(test, chain_is_empty());
    row->parent = OLDER;
    CHECK(test, chain_is("\"chain\":\"Started from the patch of run 990.\""));
    keep_the_parent_patch(row);
    CHECK(test, chain_is("\"chain\":\"Started from the patch of run 990. No change against it.\""));
    look_kit_ledger.rows[1].patch[0]++;
    CHECK(test, chain_is("\"chain\":\"Started from the patch of run 990.\""));
    row->tries = RUN_TRIES_MAX;
    CHECK(test, chain_is("\"chain\":\"Three tries were made from this patch. Finish it by hand, or start the issue again.\""));
    add_follower(RUN_PHASE_FAILED);
    CHECK(test, chain_is("\"chain\":\"Run 2000 went on from this one.\"") && look_kit_has("\"publish\":true"));
    check_published_successor(test);
    look_kit_view.patch.what = RUN_SHOW_SAID;
    CHECK(test, chain_is_empty());
}

static void t_the_press_names_the_run_its_patch_and_its_own_text(ctest_t *test) {
    (void)open_patch();
    look_kit_view.patch.hash[0] = 0xF0;
    CHECK(test, look_kit_emits());
    CHECK(test, look_kit_has("\"event\":{\"name\":\"again\",\"context\":{\"run\":\"1000\",\"patch\":"
                             "\"f01a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a\",\"note\":{\"@path\":\"/again/1000-0\"}}}"));
    CHECK(test, look_kit_has("\"args\":{\"value\":{\"@path\":\"/again/1000-0\"},\"pattern\":\"\\\\S\"}},\"message\":\"Write a note first\"}]"));
    CHECK(test, look_kit_has("\"maxLength\":500,\"value\":{\"@path\":\"/again/1000-0\"}}"));
    CHECK(test, look_kit_has("\"args\":{\"route\":\"1000-0\",\"replace\":true}"));
}

static void t_the_next_run_has_a_field_of_its_own(ctest_t *test) {
    run_ledger_row *row = open_patch();
    CHECK(test, look_kit_emits() && look_kit_has("/again/1000-0"));
    row->run_id = OLDER;
    look_kit_view.patch.run_id = OLDER;
    CHECK(test, look_kit_turns() && !look_kit_has("1000-0"));
    CHECK(test, look_kit_has("\"routes\":[\"read\",\"990-0\"]") && look_kit_has("\"run\":\"990\",\"patch\":\""));
    CHECK(test, look_kit_has("\"note\":{\"@path\":\"/again/990-0\"}") && look_kit_has("\"maxLength\":500,\"value\":{\"@path\":\"/again/990-0\"}}"));
}

static bool is_held(const char *want) {
    if (!look_kit_emits() || look_kit_has(OFFERED) || !look_kit_has(want)) return false;
    if (!look_kit_has("\"children\":[\"patch_field\",\"patch_held\",\"patch_warn\",\"patch_does\"]")) return false;
    return look_kit_has("\"@checks\":[{\"condition\":false,\"message\":\"Another try cannot start now\"},");
}

static bool is_same_field(void) {
    return look_kit_has("\"routes\":[\"read\",\"1000-0\"]") && look_kit_has("\"maxLength\":500,\"value\":{\"@path\":\"/again/1000-0\"}}");
}

static void t_a_note_stays_while_a_try_of_the_tool_works_and_after_it(ctest_t *test) {
    (void)open_patch();
    add_follower(RUN_PHASE_RUNNING);
    look_kit_view.patch.run_id = LOOK_KIT_RUN;
    CHECK(test, is_held("\"held\":\"Run 2000 is at work on this patch. A note can be sent when that run has ended.\"") && is_same_field());
    look_kit_ledger.rows[1].phase = RUN_PHASE_READY;
    CHECK(test, is_offered("\"held\":\"\"") && is_same_field());
    CHECK(test, !look_kit_has("\"condition\":false") && !look_kit_has("\"patch_held\",\"patch_warn\""));
}

static void t_a_press_in_a_window_empties_the_field(ctest_t *test) {
    static const char next[] = "\"maxLength\":500,\"value\":{\"@path\":\"/again/1000-2000\"}}";
    (void)open_patch();
    CHECK(test, look_kit_emits() && is_same_field());
    add_follower(RUN_PHASE_RUNNING);
    look_kit_ledger.rows[1].source = RUN_SOURCE_SCREEN;
    look_kit_view.patch.run_id = LOOK_KIT_RUN;
    CHECK(test, look_kit_turns() && look_kit_has("\"routes\":[\"read\",\"1000-2000\"]") && look_kit_has(next) && !look_kit_has("1000-0"));
    look_kit_ledger.rows[1].phase = RUN_PHASE_FAILED;
    CHECK(test, is_offered("\"routes\":[\"read\",\"1000-2000\"]") && look_kit_has(next) && !look_kit_has("1000-0"));
}

static void t_a_note_stays_when_no_try_can_start_any_more(ctest_t *test) {
    static const uint8_t phases[] = {RUN_PHASE_DISCARDED, RUN_PHASE_PUBLISHING, RUN_PHASE_PUBLISHED};
    static const char gone[] = "\"held\":\"No other try can start from this run. Copy your note if you still need it.\"";
    run_ledger_row *row = open_patch();
    for (size_t index = 0; index < sizeof phases; index++) {
        row->phase = phases[index];
        CHECK(test, is_held(gone) && is_same_field());
    }
    row = open_patch();
    row->tries = RUN_TRIES_MAX;
    CHECK(test, is_held(gone) && is_same_field());
}

static bool turns_without_the_note(const char *want) {
    if (!look_kit_turns() || !look_kit_has(want)) return false;
    return !look_kit_has("/again") && !look_kit_has("/nav") && !look_kit_has("routes");
}

static void t_the_typed_text_is_never_sent_over(ctest_t *test) {
    (void)open_patch();
    CHECK(test, look_kit_emits() && look_kit_has("\"again\":{},\"nav\":{\"route\":\"read\",\"stack\":[]}"));
    look_kit_view.now_us += LOOK_KIT_SECOND;
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.answer = RUN_ANSWER_UNREAD;
    CHECK(test, turns_without_the_note("Publish was refused"));
    look_kit_view.patch.parts = 2;
    look_kit_view.patch.part = 1;
    CHECK(test, turns_without_the_note("Part 2 of 2"));
}

static void t_only_an_answer_to_again_stands_at_the_field(ctest_t *test) {
    (void)open_patch();
    look_kit_view.verb = RUN_VERB_RETRY;
    look_kit_view.answer = RUN_ANSWER_UNREAD;
    look_kit_view.again = RUN_SCREEN_AGAIN_ANSWERED;
    look_kit_view.again_run = LOOK_KIT_RUN;
    look_kit_view.refused_run = LOOK_KIT_RUN;
    CHECK(test, look_kit_emits() && look_kit_has("\"children\":[\"patch_field\",\"patch_refused\",\"patch_warn\",\"patch_does\"]"));
    CHECK(test, look_kit_has("\"patch_words\",\"run_answer\",\"patch_buttons\""));
    look_kit_view.again = RUN_SCREEN_AGAIN_NONE;
    CHECK(test, look_kit_emits() && look_kit_has("\"children\":[\"patch_field\",\"patch_warn\",\"patch_does\"]"));
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.again = RUN_SCREEN_AGAIN_ASKED;
    CHECK(test, look_kit_emits() && look_kit_has("\"children\":[\"patch_field\",\"patch_warn\",\"patch_does\"]"));
    CHECK(test, look_kit_has("\"patch_words\",\"run_answer\",\"patch_buttons\""));
}

static void t_a_refused_note_stays_in_the_field_beside_the_reason(ctest_t *test) {
    (void)open_patch();
    CHECK(test, look_kit_emits() && is_same_field());
    look_kit_view.verb = RUN_VERB_RETRY;
    look_kit_view.answer = RUN_ANSWER_REFUSED;
    look_kit_view.refused_run = LOOK_KIT_RUN;
    look_kit_view.again = RUN_SCREEN_AGAIN_ANSWERED;
    look_kit_view.again_run = LOOK_KIT_RUN;
    CHECK(test, look_kit_turns() && look_kit_has("Trying again from run 1000 was refused: the note shows nothing, "
                                                  "or the project of this issue is held or closed."));
    CHECK(test, !look_kit_has("\"path\":\"/again") && !look_kit_has("\"path\":\"/nav"));
    CHECK(test, is_offered("\"children\":[\"patch_field\",\"patch_refused\",\"patch_warn\",\"patch_does\"]") && is_same_field());
}

static bool stands_at(uint64_t shown, bool wanted) {
    static const char line[] = "\"run_answer\",\"patch_buttons\"";
    look_kit_ledger.rows[0].run_id = shown;
    look_kit_view.patch.run_id = shown;
    if (!look_kit_emits() || look_kit_has(line) != wanted) return false;
    return look_kit_has("\"patch_field\",\"patch_refused\"") == (wanted && look_kit_view.verb == RUN_VERB_RETRY);
}

static void refuse(uint8_t verb, uint8_t answer, uint64_t refused_run) {
    look_kit_view.verb = verb;
    look_kit_view.answer = answer;
    look_kit_view.refused_run = refused_run;
    look_kit_view.again = verb == RUN_VERB_RETRY ? RUN_SCREEN_AGAIN_ANSWERED : RUN_SCREEN_AGAIN_NONE;
    look_kit_view.again_run = LOOK_KIT_RUN;
}

static void t_a_refusal_stands_only_on_the_page_of_its_run(ctest_t *test) {
    (void)open_patch();
    refuse(RUN_VERB_RETRY, RUN_ANSWER_WRONG_STATE, LOOK_KIT_RUN);
    CHECK(test, stands_at(LOOK_KIT_RUN, true) && stands_at(OLDER, false));
    refuse(RUN_VERB_RETRY, RUN_ANSWER_BUSY, OLDER);
    CHECK(test, stands_at(LOOK_KIT_RUN, true) && stands_at(OLDER, false));
    refuse(RUN_VERB_PUBLISH, RUN_ANSWER_UNREAD, LOOK_KIT_RUN);
    CHECK(test, stands_at(LOOK_KIT_RUN, true) && stands_at(OLDER, false));
    refuse(RUN_VERB_DISCARD, RUN_ANSWER_UNREAD, LOOK_KIT_RUN);
    CHECK(test, stands_at(LOOK_KIT_RUN, true) && stands_at(OLDER, false));
}

static void t_a_publish_held_by_a_follow_up_stands_at_its_own_run(ctest_t *test) {
    (void)open_patch();
    add_follower(RUN_PHASE_RUNNING);
    refuse(RUN_VERB_PUBLISH, RUN_ANSWER_BUSY, look_kit_ledger.rows[1].run_id);
    CHECK(test, stands_at(LOOK_KIT_RUN, true) && stands_at(OLDER, false));
}

static void t_a_refused_start_stands_on_any_page(ctest_t *test) {
    (void)open_patch();
    refuse(RUN_VERB_START, RUN_ANSWER_BUSY, 0u);
    CHECK(test, stands_at(LOOK_KIT_RUN, true) && stands_at(OLDER, true));
}

static void t_the_label_says_how_much_the_field_takes(ctest_t *test) {
    (void)open_patch();
    CHECK(test, look_kit_emits() && look_kit_has("\"label\":\"What should the agent change? (up to 500 letters)\"") && look_kit_has("\"maxLength\":500"));
}

CTEST_SUITE("run_again_look",
            {"a_refused_publish_is_said_on_the_page_that_was_pressed", t_a_refused_publish_is_said_on_the_page_that_was_pressed},
            {"the_page_waits_while_a_successor_is_publishing", t_the_page_waits_while_a_successor_is_publishing},
            {"the_button_stands_beside_a_whole_patch", t_the_button_stands_beside_a_whole_patch},
            {"the_button_is_away_when_nothing_can_follow", t_the_button_is_away_when_nothing_can_follow},
            {"a_working_follow_up_takes_the_buttons_away", t_a_working_follow_up_takes_the_buttons_away},
            {"the_page_says_where_the_run_stands", t_the_page_says_where_the_run_stands},
            {"the_press_names_the_run_its_patch_and_its_own_text", t_the_press_names_the_run_its_patch_and_its_own_text},
            {"the_next_run_has_a_field_of_its_own", t_the_next_run_has_a_field_of_its_own},
            {"a_note_stays_while_a_try_of_the_tool_works_and_after_it", t_a_note_stays_while_a_try_of_the_tool_works_and_after_it},
            {"a_press_in_a_window_empties_the_field", t_a_press_in_a_window_empties_the_field},
            {"a_note_stays_when_no_try_can_start_any_more", t_a_note_stays_when_no_try_can_start_any_more},
            {"the_typed_text_is_never_sent_over", t_the_typed_text_is_never_sent_over},
            {"only_an_answer_to_again_stands_at_the_field", t_only_an_answer_to_again_stands_at_the_field},
            {"a_refused_note_stays_in_the_field_beside_the_reason", t_a_refused_note_stays_in_the_field_beside_the_reason},
            {"a_refusal_stands_only_on_the_page_of_its_run", t_a_refusal_stands_only_on_the_page_of_its_run},
            {"a_publish_held_by_a_follow_up_stands_at_its_own_run", t_a_publish_held_by_a_follow_up_stands_at_its_own_run},
            {"a_refused_start_stands_on_any_page", t_a_refused_start_stands_on_any_page},
            {"the_label_says_how_much_the_field_takes", t_the_label_says_how_much_the_field_takes})
