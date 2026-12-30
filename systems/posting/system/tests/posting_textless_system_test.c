#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_place_kit.h"

static const char TEXTLESS_STEP[] = " action=edit reason=it has no text yet do=write its text with edit, then approve it ";
static const char TEXTLESS_ALERT[] = " action=edit post_id=";
static const char TEXTLESS_TODO[] = " do=it has no text yet; write its text with edit, then approve it ";
static const char TEXTLESS_REFUSED[] = "Not approved: the text of this post is empty. Call edit with text set to the whole text";

static evstep_rc textless_tick(uint32_t advance_s) {
    return e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, advance_s);
}

static void textless_open(ctest_t *test) {
    const editorial_route_set rule = place_kit_rule(1u, 0u);
    approval_kit_open(test, 1u, 0u);
    CHECK_EQ_I64(test, e2e_plain_rule(approval_kit_bench(), 1u, 0u), EVSTEP_DONE);
    place_kit_ids(test, 0u, PLACE_KIT_MAIN);
    place_kit_event(test, 1u, 0u, 0u);
    place_kit_drafting_on(test, 1u);
    place_kit_route(test, &rule);
}

static bool textless_says(ctest_t *test, uint16_t tool, const char *words) {
    CHECK(test, approval_kit_tool(test, tool, "{}"));
    return approval_kit_says(words);
}

static void textless_draft_waits_for_its_text(ctest_t *test) {
    CHECK(test, textless_says(test, POSTING_TOOL_WAITING, "waiting: 1\n") && approval_kit_says(TEXTLESS_STEP));
    CHECK(test, textless_says(test, POSTING_TOOL_ALERTS, TEXTLESS_ALERT) && approval_kit_says(TEXTLESS_TODO));
    CHECK(test, !place_kit_drafted_approve(test));
    CHECK(test, approval_kit_says(TEXTLESS_REFUSED));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 0u);
}

static void textless_event_begins(ctest_t *test) {
    CHECK_EQ_I64(test, textless_tick(9000u), EVSTEP_DONE);
    CHECK_EQ_I64(test, textless_tick(1u), EVSTEP_DONE);
    CHECK(test, textless_says(test, POSTING_TOOL_WAITING, "waiting: 0\n"));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("do: the event has begun, nothing to do"));
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
}

static void t_event_without_words_asks_for_text(ctest_t *test) {
    textless_open(test);
    approval_kit_name(test, "");
    CHECK_EQ_I64(test, textless_tick(1u), EVSTEP_DONE);
    textless_draft_waits_for_its_text(test);
    textless_event_begins(test);
}

static void t_empty_form_draft_asks_for_text(ctest_t *test) {
    const editorial_route_form_set form = {.route_id = 1u, .channel = 1u, .enabled = 1u, .parts = EDITORIAL_FORM_PART_TITLE};
    textless_open(test);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_FORM_SET, &form, sizeof form), EVSTEP_DONE);
    approval_kit_name(test, "");
    CHECK_EQ_I64(test, textless_tick(1u), EVSTEP_DONE);
    textless_draft_waits_for_its_text(test);
    textless_event_begins(test);
}

static void t_approved_post_losing_words_asks_for_a_look(ctest_t *test) {
    textless_open(test);
    CHECK_EQ_I64(test, textless_tick(1u), EVSTEP_DONE);
    CHECK(test, place_kit_drafted_approve(test));
    CHECK(test, place_kit_drafted_schedule(test));
    approval_kit_name(test, "");
    CHECK_EQ_I64(test, textless_tick(600u), EVSTEP_DONE);
    CHECK_EQ_I64(test, textless_tick(1u), EVSTEP_DONE);
    CHECK(test, textless_says(test, POSTING_TOOL_WAITING, " state=stale ") && approval_kit_says(" action=edit "));
    CHECK(test, textless_says(test, POSTING_TOOL_ALERTS, "alert kind=approval_lost ") && approval_kit_says(" action=edit "));
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
}

static void t_google_post_without_text_shows_what_goes_out(ctest_t *test) {
    static const char bare[] = "This post has no text, as the form of its route says: it goes out as the event's title, date and "
                               "button";
    const editorial_route_form_set form = {.route_id = E2E_PLAIN_RULES + 3u, .channel = 3u, .enabled = 1u};
    const e2e_post_spec empty = {.num = APPROVAL_KIT_EVENT, .channel = 3u, .mode = 1u, .text = "", .has_image = 1,
                                 .image_count = 1u};
    approval_kit_open(test, 3u, 0u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_FORM_SET, &form, sizeof form), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_send_draft(approval_kit_bench(), &empty), EVSTEP_DONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(bare));
    CHECK(test, !approval_kit_says("cannot go out") && !approval_kit_says("it has no text yet"));
    CHECK(test, approval_kit_approve(test));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 1u);
}

static void t_an_old_empty_form_gives_no_right_to_a_channel_without_event_fields(ctest_t *test) {
    const editorial_route_form_set form = {.route_id = E2E_PLAIN_RULES + 1u, .channel = 1u, .enabled = 1u};
    const e2e_post_spec empty = {.num = APPROVAL_KIT_EVENT, .channel = 1u, .mode = 1u, .text = "", .has_image = 1,
                                 .image_count = 1u};
    approval_kit_open(test, 1u, 0u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_FORM_SET, &form, sizeof form), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_send_draft(approval_kit_bench(), &empty), EVSTEP_DONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("it has no text yet"));
    CHECK(test, !approval_kit_approve(test));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 0u);
}

static const char *textless_named(ctest_t *test, const char *start) {
    static char args[128];
    char post[2u * EDITORIAL_ID_BYTES + 1u] = "";
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    const char *found = strstr(approval_kit_reply(), start);
    CHECK(test, found != NULL);
    if (found != NULL) memcpy(post, found + strlen(start), 2u * EDITORIAL_ID_BYTES);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"text\":\"Words for the evening\"}", post);
    return args;
}

static void t_the_drafts_line_of_waiting_all_names_a_step_that_works(ctest_t *test) {
    textless_open(test);
    approval_kit_name(test, "");
    CHECK_EQ_I64(test, textless_tick(1u), EVSTEP_DONE);
    const char *args = textless_named(test, " action=edit post_id=");
    CHECK(test, !approval_kit_says("others_to_"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_EDIT, args));
    CHECK(test, textless_says(test, POSTING_TOOL_WAITING_ALL, "\ndrafts count=1 "));
    CHECK(test, approval_kit_says(" action=approve post_id=") && !approval_kit_says("others_to_"));
    CHECK(test, place_kit_drafted_approve(test));
}

static void textless_two_drafts(ctest_t *test, const char *older, const char *newer) {
    e2e_post_spec spec = {.num = APPROVAL_KIT_EVENT, .channel = 1u, .mode = 1u, .text = older, .has_image = 1, .image_count = 1u};
    approval_kit_open(test, 1u, 0u);
    CHECK_EQ_I64(test, e2e_send_draft(approval_kit_bench(), &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, textless_tick(60u), EVSTEP_DONE);
    spec.num += 1u;
    spec.event_num = APPROVAL_KIT_EVENT;
    spec.text = newer;
    CHECK_EQ_I64(test, e2e_send_draft(approval_kit_bench(), &spec), EVSTEP_DONE);
}

static void t_drafts_that_need_different_steps_are_counted(ctest_t *test) {
    textless_two_drafts(test, "", "Come and dance");
    CHECK(test, textless_says(test, POSTING_TOOL_WAITING_ALL, "\ndrafts count=2 "));
    CHECK(test, approval_kit_says(" action=edit post_id=10000000000000000000000000000029 others_to_approve=1\n"));
    textless_two_drafts(test, "Come and dance", "");
    CHECK(test, textless_says(test, POSTING_TOOL_WAITING_ALL, "\ndrafts count=2 "));
    CHECK(test, approval_kit_says(" action=approve post_id=10000000000000000000000000000029 others_to_edit=1\n"));
}

CTEST_SUITE("posting_textless_system",
            {"event_without_words_asks_for_text",
             t_event_without_words_asks_for_text},
            {"empty_form_draft_asks_for_text",
             t_empty_form_draft_asks_for_text},
            {"approved_post_losing_words_asks_for_a_look",
             t_approved_post_losing_words_asks_for_a_look},
            {"google_post_without_text_says_what_goes_out",
             t_google_post_without_text_shows_what_goes_out},
            {"old_empty_form_gives_no_right_elsewhere",
             t_an_old_empty_form_gives_no_right_to_a_channel_without_event_fields},
            {"the_drafts_line_names_a_step_that_works", t_the_drafts_line_of_waiting_all_names_a_step_that_works},
            {"drafts_with_different_steps_are_counted", t_drafts_that_need_different_steps_are_counted})
