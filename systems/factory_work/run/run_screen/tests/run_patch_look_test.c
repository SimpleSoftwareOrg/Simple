#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"
#include "lib/fmt/said/said.h"

enum { OUT_BYTES = 65536, FILES = 3, ADDED = 120, REMOVED = 4, OLDER_RUN = 990 };

static a2ui_view_comp_t comps[RUN_SCREEN_COMPS];
static a2ui_view_prop_t props[RUN_SCREEN_PROPS];
static a2ui_view_data_t data[RUN_SCREEN_DATA];
static char text[RUN_SCREEN_TEXT];
static a2ui_view_surface_t surface;
static a2ui_view_scratch_t scratch;
static char out_room[OUT_BYTES];
static core_buf_t out;

static bool emits(void) {
    a2ui_view_caps_t caps = {RUN_SCREEN_COMPS, RUN_SCREEN_PROPS, RUN_SCREEN_DATA, RUN_SCREEN_TEXT};
    a2ui_view_mem_t mem = {comps, props, data, text};
    uiscreens_draw request = {.state = &look_kit_sight, .bytes = sizeof look_kit_sight, .out = &surface, .scratch = &scratch};
    (void)a2ui_view_init(&surface, &caps, &mem);
    (void)core_buf_init(&out, out_room, sizeof out_room);
    if (run_screen_render(&request) != A2UI_VIEW_OK) return false;
    return a2ui_view_emit_full(&surface, &scratch, &out) == A2UI_VIEW_OK;
}

static bool has(const char *part) {
    return strstr(core_buf_cstr(&out), part) != NULL;
}

static const char WITH_END[] = "\"children\":[\"patch_title\",\"patch_top\",\"run_log_area\",\"patch_low\"]";
static const char SHUT[] = "\"children\":[\"patch_title\",\"patch_top\",\"run_log_area\"]";
static const char PLAIN[] = "\"children\":[\"patch_title\",\"patch_lines\",\"run_log_area\"]";

static bool shows(const char *part) {
    return emits() && has(part);
}

static run_ledger_row *open_ready(void) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    row->files = FILES;
    row->added = ADDED;
    row->removed = REMOVED;
    return row;
}

static void t_the_page_names_the_run_the_hash_and_the_part(ctest_t *test) {
    (void)open_ready();
    (void)look_kit_patch(1, 3);
    CHECK(test, emits());
    CHECK(test, has("\"children\":[\"patch_card\"]"));
    CHECK(test, has(WITH_END) && has("\"children\":[\"patch_name\",\"patch_facts\",\"patch_words\",\"patch_buttons\"]"));
    CHECK(test, has("\"children\":[\"patch_back\",\"patch_next\",\"patch_open\",\"patch_close\"]"));
    CHECK(test, has("\"maxLines\":0,\"followTail\":false,\"diff\":true"));
    CHECK(test, has("\"patch\":{\"run\":\"1000\",\"title\":\"Patch of run 1000, #576: Ready\","
                    "\"facts\":\"Patch 1a1a1a1a, 4096 bytes, 3 files, +120 -4. Part 2 of 3, 2 shown."
                    " Publish needs all.\",\"note\":\"\","
                    "\"back\":\"0\",\"next\":\"2\",\"words\":\"The agent's output was not read: an older version made the run, "
                    "or too many were open.\",\"what\":\"2\","
                    "\"name\":\"Pull request title: Work on issue 576\","
                    "\"chain\":\"\",\"held\":\"\",\"guard\":\"\",\"publish\":false,"
                    "\"earlier\":true,\"later\":true,\"said\":false,\"patch\":true,\"stop\":false}"));
}

static void t_the_card_names_the_same_hash(ctest_t *test) {
    (void)open_ready();
    look_kit_patch(0, 1)->open = 0;
    CHECK(test, shows("\"result\":\"3 files, +120 -4, patch 1a1a1a1a check passed, without a report\""));
    CHECK(test, has("\"path\":\"/can/patch\",\"value\":true") && has("\"patch\":{}"));
    CHECK(test, has("\"maxLines\":40,\"followTail\":true,\"diff\":false") && !has("[\"patch_card\"]") && has("\"run_head\","));
}

static void t_a_run_without_a_stored_patch_has_none_to_show(ctest_t *test) {
    run_ledger_row *row = open_ready();
    look_kit_patch(0, 1)->open = 0;
    memset(row->patch, 0, sizeof row->patch);
    CHECK(test, shows("\"path\":\"/can/patch\",\"value\":false"));
    CHECK(test, !has("1a1a1a1a"));
}

static void t_the_places_to_look_at_are_named_above_the_part(ctest_t *test) {
    run_screen_patch *patch;
    (void)open_ready();
    patch = look_kit_patch(0, 2);
    patch->marked = 1;
    patch->lines[0] = 12;
    CHECK(test, shows("[\"patch_name\",\"patch_facts\",\"patch_note\",\"patch_words\",\"patch_buttons\"]") && has(WITH_END));
    CHECK(test, has("\"note\":\"1 place looks like a key or a path of this machine: line 12\""));
    for (uint32_t index = 0; index < RUN_SHOW_LINES_MAX; index++) patch->lines[index] = index + 1u;
    patch->marked = RUN_SHOW_LINES_MAX;
    CHECK(test, shows("\"note\":\"6 places look like a key or a path of this machine: lines 1, 2, 3, 4, 5, 6\""));
    patch->marked++;
    CHECK(test, shows("\"note\":\"7 places look like a key or a path of this machine: lines 1, 2, 3, 4, 5, 6 and more\""));
}

static void t_publish_waits_for_the_last_part(ctest_t *test) {
    (void)open_ready();
    (void)look_kit_patch(0, 2);
    CHECK(test, shows("Part 1 of 2, 1 shown. Publish needs all.\"") && has("\"publish\":false,\"earlier\":false"));
    (void)look_kit_patch(1, 2);
    CHECK(test, shows("Part 2 of 2.\"") && has("\"publish\":true,\"earlier\":true"));
    look_kit_patch(1, 2)->read.parts = 0;
    CHECK(test, shows("Part 2 of 2, 0 shown: open the patch again.\"") && has("\"publish\":false,\"earlier\":true"));
}

static void t_the_title_names_the_project_when_there_are_two(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    (void)look_kit_patch(0, 1);
    look_kit_two_projects(1);
    CHECK(test, shows("\"title\":\"Patch of run 1000, #576 of project 1 (W): Ready\""));
    row->project = 2;
    CHECK(test, shows("\"title\":\"Patch of run 1000, #576 of project 2 (W): Ready\""));
    look_kit_view.patch.what = RUN_SHOW_NOTE;
    CHECK(test, shows("\"title\":\"Note sent for run 1000 of project 2 (W)\""));
    look_kit_view.patch.what = RUN_SHOW_SAID;
    CHECK(test, shows("\"title\":\"What the agent says, run 1000, #576 of project 2 (W): Ready\""));
    look_kit_two_projects(0);
    row->project = 0;
    CHECK(test, shows("\"title\":\"What the agent says, run 1000, #576: Ready\""));
}

static void t_the_title_is_the_one_a_publish_sends(ctest_t *test) {
    run_ledger_row *row = open_ready();
    (void)look_kit_patch(0, 1);
    look_kit_list("576\tREADME: closes #5 @all\n", 1);
    CHECK(test, shows("\"name\":\"Pull request title: README: closes 5 all\""));
    row->phase = RUN_PHASE_PUBLISHED;
    CHECK(test, shows("\"name\":\"\"") && has("\"children\":[\"patch_facts\",") && has(SHUT));
}

static void titled(run_ledger_row *row, const char *title) {
    row->title_bytes = strlen(title) & UINT16_MAX;
    memcpy(row->title, title, row->title_bytes);
}

static void t_the_title_read_at_the_start_stays(ctest_t *test) {
    run_ledger_row *row = open_ready();
    (void)look_kit_patch(0, 1);
    look_kit_list("576\tRenamed since\n", 1);
    titled(row, "At start");
    CHECK(test, shows("\"name\":\"Pull request title: At start\""));
    row->title_bytes = 0;
    CHECK(test, shows("\"name\":\"Pull request title: Renamed since\""));
}

static void t_a_title_of_200_bytes_is_shown_whole(ctest_t *test) {
    static char title[RUN_BRIEF_TITLE_KEPT + 1];
    static char wanted[RUN_BRIEF_TITLE_KEPT + 64];
    run_ledger_row *row = open_ready();
    (void)look_kit_patch(0, 1);
    memset(title, 'w', RUN_BRIEF_TITLE_KEPT);
    titled(row, title);
    core_buf_t part;
    (void)core_buf_init(&part, wanted, sizeof wanted);
    core_buf_put_str(&part, core_str_from_cstr("\"name\":\"Pull request title: "));
    core_buf_put_str(&part, core_str_from_cstr(title));
    core_buf_put(&part, "\"", 1u);
    CHECK(test, shows(core_buf_cstr(&part)));
}

static void t_every_other_publish_opens_the_page(ctest_t *test) {
    size_t presses = 0;
    (void)open_ready();
    CHECK(test, emits());
    for (const char *place = strstr(out_room, "{\"name\":\"publish\""); place != NULL; place = strstr(place + 1, "{\"name\":\"publish\"")) presses++;
    CHECK_EQ_U64(test, presses, 1u);
    CHECK(test, has("{\"name\":\"publish\",\"context\":{\"run\":{\"@path\":\"/patch/run\"}}"));
}

static void t_a_lost_patch_shows_no_text_and_no_publish(ctest_t *test) {
    (void)open_ready();
    look_kit_patch(0, 0)->status = RUN_SHOW_LOST;
    CHECK(test, shows("[\"patch_name\",\"patch_facts\",\"patch_note\",\"patch_words\",\"patch_buttons\"]") && has(WITH_END));
    CHECK(test, has("\"children\":[\"patch_close\"]"));
    CHECK(test, has("\"note\":\"The stored patch is missing or does not match this hash, so its text is not shown and Publish is off.\""));
    CHECK(test, has("\"publish\":false,\"earlier\":false,\"later\":false,"));
    CHECK(test, has("Patch 1a1a1a1a, 4096 bytes, 3 files, +120 -4\""));
}

static void t_publish_belongs_to_this_run_and_this_hash(ctest_t *test) {
    run_ledger_row *row = open_ready();
    run_screen_patch *patch = look_kit_patch(0, 1);
    CHECK(test, shows("\"publish\":true,\"earlier\":false"));
    patch->hash[sizeof patch->hash - 1u]++;
    CHECK(test, shows("\"publish\":false,\"earlier\":false"));
    patch = look_kit_patch(0, 1);
    patch->bytes++;
    CHECK(test, shows("\"publish\":false,\"earlier\":false"));
    patch = look_kit_patch(0, 1);
    patch->run_id = OLDER_RUN;
    CHECK(test, shows("\"publish\":false,\"earlier\":false") && has("\"title\":\"Patch of run 990\""));
    (void)look_kit_patch(0, 1);
    row->phase = RUN_PHASE_PUBLISHING;
    CHECK(test, shows("\"publish\":false,\"earlier\":false"));
}

static void t_an_earlier_run_is_published_from_its_own_page(ctest_t *test) {
    run_ledger_row *row = open_ready();
    (void)look_kit_patch(0, 1);
    row[1] = row[0];
    row[0].run_id = OLDER_RUN;
    look_kit_view.patch.run_id = OLDER_RUN;
    row[1].phase = RUN_PHASE_RUNNING;
    look_kit_ledger.used = 2;
    CHECK(test, shows("\"patch\":{\"run\":\"990\",\"title\":\"Patch of run 990, #576: Ready\""));
    CHECK(test, has("\"publish\":true,\"earlier\":false") && has("\"run\":\"1000\""));
    CHECK(test, has("\"publish\",\"context\":{\"run\":{\"@path\":\"/patch/run\"}}"));
}

static void t_a_run_refused_for_good_promises_no_publish(ctest_t *test) {
    run_ledger_row *row = open_ready();
    run_screen_patch *patch = look_kit_patch(0, 2);
    row->refused = RUN_WHY_SECRET;
    CHECK(test, shows("Part 1 of 2.\"") && has("\"publish\":false,\"earlier\":false,\"later\":true"));
    CHECK(test, !has("Publish needs all"));
    CHECK(test, has("\"note\":\"Publish is off for good: the patch or the text of the pull request contains a key or a login token.\""));
    CHECK(test, has("[\"patch_facts\",\"patch_note\",\"patch_words\",\"patch_buttons\"]") && has(SHUT));
    patch->marked = 1;
    patch->lines[0] = 12;
    CHECK(test, shows("contains a key or a login token. 1 place looks like a key or a path of this machine: line 12\""));
    patch->what = RUN_SHOW_SAID;
    CHECK(test, emits() && !has("Publish is off for good"));
}

static void t_a_failed_publish_is_named_and_still_possible(ctest_t *test) {
    run_ledger_row *row = open_ready();
    run_screen_patch *patch = look_kit_patch(0, 1);
    row->stage = RUN_STAGE_PUBLISH;
    row->reason = RUN_WHY_DIFFERENT;
    CHECK(test, shows("\"note\":\"Publishing failed: the change does not equal the patch that was shown. Publish is still possible.\""));
    CHECK(test, has("\"publish\":true,\"earlier\":false") && has("\"patch_facts\",\"patch_note\","));
    patch->marked = 1;
    patch->lines[0] = 12;
    CHECK(test, shows("Publish is still possible. 1 place looks like a key or a path of this machine: line 12\""));
    patch->what = RUN_SHOW_SAID;
    CHECK(test, emits() && !has("Publish is still possible"));
    patch->open = 0;
    CHECK(test, shows("\"why\":\"Publishing failed: the change does not equal the patch that was shown.\""));
}

static void t_the_failure_goes_with_the_next_try(ctest_t *test) {
    run_ledger_row *row = open_ready();
    (void)look_kit_patch(0, 1);
    row->stage = RUN_STAGE_PUBLISH;
    row->reason = RUN_WHY_DIFFERENT;
    row->phase = RUN_PHASE_PUBLISHING;
    CHECK(test, emits() && !has("Publishing failed") && has("\"note\":\"\""));
    row->phase = RUN_PHASE_PUBLISHED;
    CHECK(test, emits() && !has("Publishing failed") && has("\"note\":\"\""));
}

static void t_a_failed_publish_of_an_earlier_run_is_named(ctest_t *test) {
    run_ledger_row *row = open_ready();
    (void)look_kit_patch(0, 1);
    row[1] = row[0];
    row[0].run_id = OLDER_RUN;
    row[0].stage = RUN_STAGE_PUBLISH;
    row[0].reason = RUN_WHY_BRANCH;
    look_kit_view.patch.run_id = OLDER_RUN;
    look_kit_ledger.used = 2;
    CHECK(test, shows("\"note\":\"Publishing failed: the branch on the server was moved or does not stand on the base of the run. "
                      "Publish is still possible.\""));
}

static void t_the_agents_words_are_offered_when_there_are_some(ctest_t *test) {
    open_ready()->has_report = 1;
    look_kit_ledger.rows[0].said.status = RUN_SAID_UNREAD;
    (void)look_kit_patch(0, 2);
    CHECK(test, shows("\"children\":[\"patch_back\",\"patch_next\",\"patch_said\",\"patch_open\",\"patch_close\"]"));
    look_kit_ledger.rows[0].has_report = 0;
    CHECK(test, shows("\"children\":[\"patch_back\",\"patch_next\",\"patch_open\",\"patch_close\"]"));
}

static const char BOTH_ENDS[] = "\"justify\":\"spaceBetween\",\"children\":[\"patch_publish\",\"patch_discard\"]";

static void t_the_ends_have_no_further_part(ctest_t *test) {
    (void)open_ready();
    (void)look_kit_patch(0, 2);
    CHECK(test, shows("\"earlier\":false,\"later\":true,"));
    CHECK(test, has("\"children\":[\"patch_back\",\"patch_next\",\"patch_open\",\"patch_close\"]"));
    (void)look_kit_patch(1, 2);
    CHECK(test, shows("\"earlier\":true,\"later\":false,"));
    CHECK(test, has("\"children\":[\"patch_back\",\"patch_next\",\"patch_open\",\"patch_close\"]") && has(BOTH_ENDS));
    (void)look_kit_patch(0, 1);
    CHECK(test, shows("\"children\":[\"patch_open\",\"patch_close\"]") && has(BOTH_ENDS));
}

static bool publish_stands_below(uint32_t parts, uint32_t part, bool words, uint8_t what) {
    run_ledger_row *row = open_ready();
    row->has_report = 1;
    row->said.status = words ? RUN_SAID_UNREAD : 0u;
    look_kit_patch(part, parts)->what = what;
    if (!emits() || !has("\"patch_close\"]") || has(",\"patch_publish\"")) return false;
    if (what == RUN_SHOW_PATCH && part + 1u == parts) return has(BOTH_ENDS);
    return has("\"justify\":\"end\",\"children\":[\"patch_discard\"]") && !has("[\"patch_publish\"");
}

static void t_publish_stands_below_the_patch_and_not_in_the_row_of_buttons(ctest_t *test) {
    for (uint32_t parts = 1; parts <= 3u; parts++) {
        for (uint32_t part = 0; part < parts; part++) {
            CHECK(test, publish_stands_below(parts, part, false, RUN_SHOW_PATCH));
            CHECK(test, publish_stands_below(parts, part, true, RUN_SHOW_PATCH));
            CHECK(test, publish_stands_below(parts, part, true, RUN_SHOW_SAID));
        }
    }
}

static void t_an_answer_shows_on_the_page(ctest_t *test) {
    (void)open_ready();
    (void)look_kit_patch(0, 1);
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.refused_run = LOOK_KIT_RUN;
    look_kit_view.answer = RUN_ANSWER_WRONG_STATE;
    CHECK(test, shows("[\"patch_name\",\"patch_facts\",\"patch_words\",\"run_answer\",\"patch_buttons\"]") && has(WITH_END));
}

static const char FULLEST_LINES[] = "\"children\":[\"patch_name\",\"patch_facts\",\"patch_note\",\"patch_words\",\"run_answer\",\"patch_buttons\"]";

static void t_a_warning_and_a_refusal_leave_the_buttons(ctest_t *test) {
    run_screen_patch *patch;
    (void)open_ready();
    patch = look_kit_patch(0, 1);
    patch->marked = 1;
    patch->lines[0] = 12;
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.refused_run = LOOK_KIT_RUN;
    look_kit_view.answer = RUN_ANSWER_UNREAD;
    CHECK(test, emits());
    CHECK(test, has(FULLEST_LINES) && has(WITH_END) && has(BOTH_ENDS));
    look_kit_view.verb = RUN_VERB_DISCARD;
    CHECK(test, shows(FULLEST_LINES) && has(WITH_END) && has(BOTH_ENDS));
    CHECK(test, has("Discard was refused"));
}

static run_ledger_row *open_words(uint32_t part, uint32_t parts) {
    run_ledger_row *row = open_ready();
    row->said = (run_ledger_said){.bytes = 1, .commands = 62, .failed = 9, .status = RUN_SAID_WHOLE, .message = SAID_MESSAGE};
    row->has_report = 1;
    look_kit_patch(part, parts)->what = RUN_SHOW_SAID;
    return row;
}

static void t_the_words_of_the_agent_have_their_own_page(ctest_t *test) {
    (void)open_words(0, 2);
    look_kit_view.patch.marked = 3;
    CHECK(test, emits());
    CHECK(test, has("\"children\":[\"patch_facts\",\"patch_note\",\"patch_buttons\"]") && has(PLAIN));
    CHECK(test, has("\"children\":[\"patch_back\",\"patch_next\",\"patch_show\",\"patch_close\"]"));
    CHECK(test, has("\"title\":\"What the agent says, run 1000, #576: Ready\","
                    "\"facts\":\"Words of the agent, not checked by the factory. Part 1 of 2.\""));
    CHECK(test, has("\"note\":\"Places that look like a key or a path of this machine: 3. "));
    CHECK(test, has("\"what\":\"3\",\"name\":\"\",\"chain\":\"\",\"held\":\"\",\"guard\":\"\",\"publish\":false,"
                    "\"earlier\":false,\"later\":true,\"said\":true,\"patch\":true,\"stop\":false}"));
    CHECK(test, has("\"maxLines\":0,\"followTail\":false,\"diff\":false"));
}

static void t_the_patch_page_leads_to_the_words(ctest_t *test) {
    (void)open_words(0, 1);
    (void)look_kit_patch(0, 1);
    CHECK(test, shows("\"words\":\"According to the agent's output: a last message, 62 commands, 9 failed. "
                      "Its claimed checks go public.\","
                      "\"what\":\"2\""));
    CHECK(test, has("\"publish\":true,\"earlier\":false,\"later\":false,\"said\":true,\"patch\":true,\"stop\":false}"));
    look_kit_view.patch.open = 0;
    CHECK(test, shows("\"path\":\"/can/said\",\"value\":true"));
}

static bool goes_public(uint8_t phase, uint8_t verdict, uint32_t pull) {
    run_ledger_row *row = open_words(0, 1);
    (void)look_kit_patch(0, 1);
    row->phase = phase;
    row->verdict = verdict;
    row->pull = pull;
    return emits() && has("a last message, 62 commands, 9 failed.") && has("Its claimed checks go public.");
}

static void t_claims_go_public_only_with_a_publish(ctest_t *test) {
    CHECK(test, goes_public(RUN_PHASE_READY, RUN_PATCH_GOOD, 0));
    CHECK(test, goes_public(RUN_PHASE_PUBLISHING, RUN_PATCH_GOOD, 0));
    CHECK(test, !goes_public(RUN_PHASE_READY, RUN_PATCH_TOO_LARGE, 0) && has("9 failed."));
    CHECK(test, !goes_public(RUN_PHASE_PUBLISHED, RUN_PATCH_GOOD, 912) && has("9 failed."));
    CHECK(test, !goes_public(RUN_PHASE_DISCARDED, RUN_PATCH_GOOD, 0) && has("9 failed."));
}

static void t_words_that_cannot_be_read_are_not_shown(ctest_t *test) {
    (void)open_words(0, 0);
    look_kit_view.patch.status = RUN_SHOW_LOST;
    CHECK(test, shows("\"note\":\"The stored text cannot be read, so it is not shown.\""));
    CHECK(test, has("\"facts\":\"Words of the agent, not checked by the factory.\"") && has("\"publish\":false"));
}

static run_ledger_row *open_note(uint8_t status) {
    run_ledger_row *row = open_ready();
    run_screen_patch *patch;
    row->parent = OLDER_RUN;
    patch = look_kit_patch(0, 1);
    patch->what = RUN_SHOW_NOTE;
    patch->status = status;
    return row;
}

static void t_the_note_has_a_page_of_its_own(ctest_t *test) {
    (void)open_note(RUN_SHOW_WHOLE);
    CHECK(test, shows("\"title\":\"Note sent for run 1000\",\"facts\":\"Sent to start this run from the patch of run 990.\",\"note\":\"\""));
    CHECK(test, has(PLAIN) && has("\"children\":[\"patch_facts\",\"patch_buttons\"]"));
    CHECK(test, has("\"children\":[\"patch_show\",\"patch_close\"]") && has("\"publish\":false"));
    CHECK(test, has("\"what\":\"5\"") && has("\"maxLines\":0,\"followTail\":false,\"diff\":false"));
}

static void t_a_follow_up_has_a_note_button(ctest_t *test) {
    run_ledger_row *row = open_ready();
    row->parent = OLDER_RUN;
    look_kit_patch(0, 1)->open = 0;
    CHECK(test, shows("\"run_show\",\"run_memo\","));
    look_kit_patch(0, 1)->open = 1;
    CHECK(test, shows("\"patch_memo\",\"patch_open\""));
    row->parent = 0;
    CHECK(test, emits() && !has("\"patch_memo\",\"patch_"));
}

static void t_a_note_that_is_not_shown_says_why(ctest_t *test) {
    run_ledger_row *row = open_note(RUN_SHOW_LOST);
    CHECK(test, shows("\"note\":\"The note is no longer kept.\""));
    row->stage = RUN_STAGE_BRIEF;
    row->reason = RUN_BRIEF_WHY_SECRET;
    CHECK(test, shows("\"note\":\"Not shown: a key or a login token is in the note or in the issue.\""));
    row->reason = RUN_BRIEF_WHY_UNCHECKED;
    CHECK(test, shows("\"note\":\"Not shown: the note was not checked for a key.\""));
}

CTEST_SUITE("run_patch_look",
            {"the_note_has_a_page_of_its_own", t_the_note_has_a_page_of_its_own},
            {"a_follow_up_has_a_note_button", t_a_follow_up_has_a_note_button},
            {"a_note_that_is_not_shown_says_why", t_a_note_that_is_not_shown_says_why},
            {"the_page_names_the_run_the_hash_and_the_part", t_the_page_names_the_run_the_hash_and_the_part},
            {"the_card_names_the_same_hash", t_the_card_names_the_same_hash},
            {"a_run_without_a_stored_patch_has_none_to_show", t_a_run_without_a_stored_patch_has_none_to_show},
            {"the_places_to_look_at_are_named_above_the_part", t_the_places_to_look_at_are_named_above_the_part},
            {"publish_waits_for_the_last_part", t_publish_waits_for_the_last_part},
            {"the_title_names_the_project_when_there_are_two", t_the_title_names_the_project_when_there_are_two},
            {"the_title_is_the_one_a_publish_sends", t_the_title_is_the_one_a_publish_sends},
            {"the_title_read_at_the_start_stays", t_the_title_read_at_the_start_stays},
            {"a_title_of_200_bytes_is_shown_whole", t_a_title_of_200_bytes_is_shown_whole},
            {"every_other_publish_opens_the_page", t_every_other_publish_opens_the_page},
            {"a_lost_patch_shows_no_text_and_no_publish", t_a_lost_patch_shows_no_text_and_no_publish},
            {"publish_belongs_to_this_run_and_this_hash", t_publish_belongs_to_this_run_and_this_hash},
            {"an_earlier_run_is_published_from_its_own_page", t_an_earlier_run_is_published_from_its_own_page},
            {"a_run_refused_for_good_promises_no_publish", t_a_run_refused_for_good_promises_no_publish},
            {"a_failed_publish_is_named_and_still_possible", t_a_failed_publish_is_named_and_still_possible},
            {"the_failure_goes_with_the_next_try", t_the_failure_goes_with_the_next_try},
            {"a_failed_publish_of_an_earlier_run_is_named", t_a_failed_publish_of_an_earlier_run_is_named},
            {"the_agents_words_are_offered_when_there_are_some", t_the_agents_words_are_offered_when_there_are_some},
            {"the_ends_have_no_further_part", t_the_ends_have_no_further_part},
            {"publish_stands_below_the_patch_and_not_in_the_row_of_buttons", t_publish_stands_below_the_patch_and_not_in_the_row_of_buttons},
            {"an_answer_shows_on_the_page", t_an_answer_shows_on_the_page},
            {"a_warning_and_a_refusal_leave_the_buttons", t_a_warning_and_a_refusal_leave_the_buttons},
            {"the_words_of_the_agent_have_their_own_page", t_the_words_of_the_agent_have_their_own_page},
            {"the_patch_page_leads_to_the_words", t_the_patch_page_leads_to_the_words},
            {"claims_go_public_only_with_a_publish", t_claims_go_public_only_with_a_publish},
            {"words_that_cannot_be_read_are_not_shown", t_words_that_cannot_be_read_are_not_shown})
