#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_composed_kit.h"
#include "systems/posting/system/tests/posting_place_kit.h"

enum { PERSON_BOT = 1, PERSON_CAN_EDIT = 1, PERSON_CAN_DELETE = 2, PERSON_MOVE_S = 3600,
       PERSON_PUBLISHED = 1, PERSON_HIDDEN = 4 };

static const char PERSON_LIVE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char PERSON_OWN_RETIMED[] = ",\"text\":\"Our night starts at 13:00. Bring friends.\"";
static const char PERSON_SIMPLES[] = ",\"text\":\"Winter Show\"";
static const char PERSON_OWN[] = ",\"text\":\"Our night starts at 12:00. Bring friends.\"";

static void person_go_live_on(ctest_t *test, uint16_t flags) {
    editorial_route_set rule = place_kit_rule(1, 0);
    approval_kit_open(test, PERSON_BOT, flags);
    CHECK_EQ_I64(test, e2e_plain_rule(approval_kit_bench(), PERSON_BOT, 0), EVSTEP_DONE);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    place_kit_drafting_on(test, 1);
    place_kit_route(test, &rule);
    place_kit_event(test, 1, 0, 0);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_EDIT, PERSON_OWN));
    CHECK(test, place_kit_drafted_approve(test));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, PERSON_LIVE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void person_go_live(ctest_t *test) {
    person_go_live_on(test, PERSON_CAN_EDIT);
}

static void person_move_to(ctest_t *test, int64_t hours) {
    approval_kit_event(test, APPROVAL_KIT_START + hours * PERSON_MOVE_S, 1);
    approval_kit_run_to_call(test);
}

static void person_move(ctest_t *test) {
    person_move_to(test, 1);
}

static bool person_says_all(void) {
    static const char *const parts[] = {
        "state: stale\n", "\nplace: is online already\n", "online: this post is live and stays online as it is.",
        " If the text online names the old time, it is wrong now. To correct it, call edit, then approve.\n",
        "kept: a person wrote this text, so it was not replaced. Changed since: the start, from 12:00 to 13:00.\n",
        "edited_text_new_time is their text with the new time (changed in 1 place);",
        "\n| Our night starts at 13:00. Bring friends.\n", "\n| Winter Show\n", "\ntext:\nOur night starts at 12:00. Bring friends."};
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        if (!approval_kit_says(parts[index])) return false;
    }
    return true;
}

static void person_correct_with(ctest_t *test, const char *text) {
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_EDIT, text));
    CHECK(test, place_kit_drafted_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessageCaption"));
}

static void t_a_moved_start_keeps_the_words_of_a_person(ctest_t *test) {
    uint32_t edits;
    person_go_live(test);
    edits = approval_kit_count(EDITORIAL_EDIT_WANTED);
    person_move(test);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_EDIT_WANTED), edits);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 1);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, person_says_all());
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says(" state=stale ") && approval_kit_says(" action=show "));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_nothing_goes_out_before_the_choice(ctest_t *test) {
    person_go_live(test);
    person_move(test);
    CHECK(test, !place_kit_drafted_approve(test));
    CHECK(test, !place_kit_drafted_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, person_says_all());
}

static void t_the_own_words_go_out_with_the_new_time(ctest_t *test) {
    person_go_live(test);
    person_move(test);
    person_correct_with(test, PERSON_OWN_RETIMED);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Our night starts at 13:00. Bring friends."));
    approval_kit_answer(test, PERSON_LIVE);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, !approval_kit_says("kept:"));
}

static void t_the_text_of_the_system_is_a_choice(ctest_t *test) {
    person_go_live(test);
    person_move(test);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "Winter Show"));
    person_correct_with(test, PERSON_SIMPLES);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Winter Show"));
}

static void person_second_move_keeps(ctest_t *test, uint32_t calls) {
    uint32_t edits = approval_kit_count(EDITORIAL_EDIT_WANTED);
    person_move_to(test, 2);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_EDIT_WANTED), edits);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("state: stale\n"));
    CHECK(test, approval_kit_says("Changed since: the start, from 13:00 to 14:00.\n"));
    CHECK(test, approval_kit_says("\n| Our night starts at 14:00. Bring friends.\n"));
    CHECK(test, approval_kit_says("\ntext:\nOur night starts at 13:00. Bring friends."));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" action=show "));
}

static bool person_is_told(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says("the event of a live post changed: its start, from 2027-01-15 ") &&
           approval_kit_says(" to 2027-01-15 14:00;") && approval_kit_says(" do=the text was kept: call show, choose a text");
}

static void t_a_second_move_keeps_a_correction_that_is_live(ctest_t *test) {
    person_go_live(test);
    person_move(test);
    person_correct_with(test, PERSON_OWN_RETIMED);
    approval_kit_answer(test, PERSON_LIVE);
    person_second_move_keeps(test, 2);
    CHECK(test, person_is_told(test));
}

static void t_a_second_move_keeps_a_correction_nobody_approved_yet(ctest_t *test) {
    person_go_live(test);
    person_move(test);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_EDIT, PERSON_OWN_RETIMED));
    CHECK(test, approval_kit_says("Nothing goes out before it is approved: look at it with show."));
    person_second_move_keeps(test, 1);
    CHECK(test, person_is_told(test));
}

static void t_a_second_move_keeps_a_correction_on_its_way(ctest_t *test) {
    person_go_live(test);
    person_move(test);
    person_correct_with(test, PERSON_OWN_RETIMED);
    person_second_move_keeps(test, 2);
    approval_kit_answer(test, PERSON_LIVE);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("\n| Our night starts at 14:00. Bring friends.\n"));
    CHECK(test, person_is_told(test));
}

static void t_a_first_send_overtaken_by_a_move_is_told(ctest_t *test) {
    approval_kit_open(test, PERSON_BOT, PERSON_CAN_EDIT);
    approval_kit_schedule(test, PERSON_BOT, POSTING_BENCH_START_UTC + 60);
    approval_kit_run_to_call(test);
    person_move_to(test, 2);
    approval_kit_answer(test, PERSON_LIVE);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("its start, from 2027-01-15 12:00 to 2027-01-15 14:00;"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("the old text is still online") && !approval_kit_says(" count=2 "));
}

static void person_rewritten_on_its_way(ctest_t *test) {
    editorial_route_set rule = place_kit_rule(1, 0);
    approval_kit_open(test, PERSON_BOT, PERSON_CAN_EDIT);
    CHECK_EQ_I64(test, e2e_plain_rule(approval_kit_bench(), PERSON_BOT, 0), EVSTEP_DONE);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    place_kit_drafting_on(test, 1);
    place_kit_route(test, &rule);
    place_kit_event(test, 1, 0, 0);
    CHECK(test, place_kit_drafted_approve(test));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    person_move_to(test, 1);
    person_move_to(test, 2);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("state: draft\n"));
    approval_kit_answer(test, PERSON_LIVE);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_a_first_send_rewritten_before_its_answer_is_told(ctest_t *test) {
    person_rewritten_on_its_way(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("its start, from 2027-01-15 12:00 to 2027-01-15 14:00;"));
    CHECK(test, approval_kit_says("the old text is still online"));
    person_move_to(test, 0);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, !approval_kit_says("the old text is still online"));
}

static void t_a_correction_rewritten_before_its_answer_is_told(ctest_t *test) {
    person_rewritten_on_its_way(test);
    CHECK(test, place_kit_drafted_approve(test));
    for (uint32_t round = 0; round < 2; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    person_move_to(test, 3);
    person_move_to(test, 4);
    approval_kit_answer(test, PERSON_LIVE);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("its start, from 2027-01-15 14:00 to 2027-01-15 16:00;"));
    CHECK(test, approval_kit_says("the old text is still online"));
}

static void person_lineup(ctest_t *test, const char *names) {
    static unsigned char room[256];
    calendar_event_content_set event = {.djs_bytes = (uint16_t)strlen(names)};
    posting_bench_id(event.event_id, 0x20u, APPROVAL_KIT_EVENT);
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, names, event.djs_bytes);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, room,
                                            (uint32_t)sizeof event + event.djs_bytes), EVSTEP_DONE);
    approval_kit_run_to_call(test);
}

static const char *person_takes_new_text(void) {
    static char args[1024];
    static const char HEAD[] = "\nnew_text (without the \"| \" before each line):\n";
    const char *line = strstr(approval_kit_reply(), HEAD);
    size_t used = 0;
    if (line == NULL) return "";
    for (line += sizeof HEAD - 1u; strncmp(line, "| ", 2u) == 0; line += strcspn(line, "\n") + 1u) {
        used += (size_t)snprintf(args + used, sizeof args - used, "%s%.*s", used == 0u ? ",\"text\":\"" : "\\n",
                                 (int)strcspn(line + 2u, "\n"), line + 2u);
        if (used + 2u > sizeof args) return "";
    }
    memcpy(args + used, "\"", 2u);
    return args;
}

static void t_a_suggested_text_with_an_unseen_sign_is_refused_by_edit(ctest_t *test) {
    uint32_t edits;
    person_go_live(test);
    person_lineup(test, "First\xe2\x80\xa8" "Band");
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("First\xe2\x80\xa8" "Band"));
    edits = approval_kit_count(EDITORIAL_EDIT_WANTED);
    CHECK(test, !place_kit_drafted_tool(test, POSTING_TOOL_EDIT, person_takes_new_text()));
    CHECK(test, approval_kit_says("Refused: the text has a sign that nobody can see, in line ") && approval_kit_says("First\" (U+2028, a line break"));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_EDIT_WANTED), edits);
    person_lineup(test, "First Band");
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("First Band"));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_EDIT, person_takes_new_text()));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_EDIT_WANTED), edits + 1u);
}

static void person_corrects_the_lineup(ctest_t *test) {
    editorial_route_set rule = place_kit_rule(1, 0);
    approval_kit_open(test, PERSON_BOT, PERSON_CAN_EDIT);
    CHECK_EQ_I64(test, e2e_plain_rule(approval_kit_bench(), PERSON_BOT, 0), EVSTEP_DONE);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    place_kit_drafting_on(test, 1);
    place_kit_route(test, &rule);
    place_kit_event(test, 1, 0, 0);
    person_lineup(test, "First Band");
    CHECK(test, place_kit_drafted_approve(test));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, PERSON_LIVE);
    person_lineup(test, "Second Band");
    CHECK(test, place_kit_drafted_approve(test));
    for (uint32_t round = 0; round < 2; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_a_new_lineup_while_a_correction_is_on_its_way_is_told(ctest_t *test) {
    person_corrects_the_lineup(test);
    person_lineup(test, "Third Band");
    person_lineup(test, "Fourth Band");
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("Fourth Band"));
    approval_kit_answer(test, PERSON_LIVE);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("the old text is still online"));
    person_lineup(test, "Second Band");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, !approval_kit_says("the old text is still online"));
}

static void t_a_second_move_after_the_text_of_the_system_writes_again(ctest_t *test) {
    approval_kit_open(test, PERSON_BOT, PERSON_CAN_EDIT);
    approval_kit_schedule(test, PERSON_BOT, POSTING_BENCH_START_UTC + 60);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, PERSON_LIVE);
    person_move_to(test, 1);
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, PERSON_LIVE);
    person_move_to(test, 2);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("state: draft\n"));
}

static void person_edit_is_refused(ctest_t *test, const char *way) {
    CHECK(test, !place_kit_drafted_tool(test, POSTING_TOOL_EDIT, PERSON_OWN_RETIMED));
    CHECK(test, approval_kit_says("Not changed: this post is live"));
    CHECK(test, approval_kit_says(way));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
}

static void person_edits_a_live_post(ctest_t *test, uint16_t flags) {
    person_go_live_on(test, flags);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_EDIT, PERSON_OWN_RETIMED));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 1);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("state: draft\n"));
    CHECK(test, place_kit_drafted_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessageCaption"));
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Our night starts at 13:00. Bring friends."));
}

static void t_an_edit_of_a_live_post_is_a_new_draft(ctest_t *test) {
    person_edits_a_live_post(test, PERSON_CAN_EDIT | PERSON_CAN_DELETE);
}

static void t_an_edit_of_a_live_post_needs_no_right_to_delete(ctest_t *test) {
    person_edits_a_live_post(test, PERSON_CAN_EDIT);
}

static void t_an_edit_of_a_live_post_names_the_hand_last(ctest_t *test) {
    person_go_live_on(test, 0);
    person_edit_is_refused(test, "Simple cannot change or delete it on this channel. Remove it there by hand, call withdraw and do what its answer says,");
    person_go_live_on(test, PERSON_CAN_DELETE);
    person_edit_is_refused(test, "call withdraw, which takes it down,");
}

static void t_an_edit_of_an_approved_post_names_the_way(ctest_t *test) {
    approval_kit_open(test, PERSON_BOT, PERSON_CAN_EDIT);
    approval_kit_schedule(test, PERSON_BOT, POSTING_BENCH_START_UTC + 600);
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, PERSON_OWN));
    CHECK(test, approval_kit_says("Not changed: this post is approved. To change it, call withdraw, then edit, approve and schedule."));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, PERSON_OWN));
}

static void t_an_approved_correction_is_not_held_for_the_week(ctest_t *test) {
    const editorial_rule_week_batch rule = {.channel = 1, .enabled = 1};
    const posting_bench_call other = {.num = 77u, .rev = 1u, .person = 7u, .text = "Other night", .actor = EDITORIAL_ORIGIN_PERSON};
    person_go_live_on(test, PERSON_CAN_EDIT | PERSON_CAN_DELETE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_draft(approval_kit_bench(), &other), EVSTEP_DONE);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_EDIT, PERSON_OWN_RETIMED));
    CHECK(test, place_kit_drafted_approve(test));
    CHECK(test, approval_kit_says("it changes the post that is live"));
    CHECK(test, !approval_kit_says("held for the week"));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2u);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
}

static const char PERSON_BY_HAND[] = "old post remains live; remove it by hand";

static bool person_alert_says(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(words);
}

static void person_withdrawal_is(ctest_t *test, bool stands, bool is_taken_back) {
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, person_alert_says(test, PERSON_BY_HAND), stands);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK_EQ_I64(test, approval_kit_says("online: this post was withdrawn and is wanted again since the text approved on Friday, 15 January 2027 at "),
                 is_taken_back);
}

static void t_a_withdrawal_stands_until_a_text_is_approved(ctest_t *test) {
    person_go_live(test);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_WITHDRAW, ""));
    person_withdrawal_is(test, true, false);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_EDIT, PERSON_OWN_RETIMED));
    person_withdrawal_is(test, true, false);
    CHECK(test, approval_kit_says("online: this post was withdrawn and its message is still online. To end it, delete it there by hand, then"
                                  " call resolve as `alerts` says. Or approve this new text: then the post is wanted again and"
                                  " the text changes the live message.\n"));
    CHECK(test, !approval_kit_says("stays online as it is"));
    CHECK(test, place_kit_drafted_approve(test));
    person_withdrawal_is(test, false, true);
    approval_kit_answer(test, PERSON_LIVE);
    person_withdrawal_is(test, false, true);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_WITHDRAW, ""));
    person_withdrawal_is(test, true, false);
}

static void t_news_of_the_event_do_not_hide_a_withdrawal(ctest_t *test) {
    static const uint8_t statuses[] = {PERSON_HIDDEN, PERSON_PUBLISHED};
    person_go_live(test);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_EDIT, PERSON_OWN_RETIMED));
    for (size_t index = 0; index < sizeof statuses; index++) {
        approval_kit_event(test, APPROVAL_KIT_START, statuses[index]);
        approval_kit_run_to_call(test);
        CHECK(test, person_alert_says(test, PERSON_BY_HAND) && !approval_kit_says("hidden"));
    }
    person_move(test);
    CHECK(test, person_alert_says(test, PERSON_BY_HAND) && !approval_kit_says("the event of a live post changed"));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static const char PERSON_IS_HIDDEN[] = "the event is hidden in the calendar; its post is still online";

static void person_waits(ctest_t *test) {
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
}

static void person_withdraws_of_a_hidden_event(ctest_t *test) {
    person_go_live(test);
    approval_kit_event(test, APPROVAL_KIT_START, PERSON_HIDDEN);
    person_waits(test);
    CHECK(test, person_alert_says(test, PERSON_IS_HIDDEN));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_WITHDRAW, ""));
    person_waits(test);
    CHECK(test, person_alert_says(test, PERSON_BY_HAND) && !approval_kit_says(PERSON_IS_HIDDEN));
}

static void t_a_withdrawal_taken_back_tells_of_the_hidden_event_again(ctest_t *test) {
    person_withdraws_of_a_hidden_event(test);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_EDIT, PERSON_OWN_RETIMED));
    CHECK(test, place_kit_drafted_approve(test));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_EDIT, PERSON_SIMPLES));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_REJECT, ""));
    person_waits(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, person_alert_says(test, PERSON_IS_HIDDEN) && !approval_kit_says(PERSON_BY_HAND));
    approval_kit_event(test, APPROVAL_KIT_START, PERSON_PUBLISHED);
    person_waits(test);
    CHECK(test, !person_alert_says(test, PERSON_IS_HIDDEN));
}

CTEST_SUITE("posting_follow_person",
            {"a_withdrawal_taken_back_tells_of_the_hidden_event_again", t_a_withdrawal_taken_back_tells_of_the_hidden_event_again},
            {"news_of_the_event_do_not_hide_a_withdrawal", t_news_of_the_event_do_not_hide_a_withdrawal},
            {"a_withdrawal_stands_until_a_text_is_approved", t_a_withdrawal_stands_until_a_text_is_approved},
            {"an_approved_correction_is_not_held_for_the_week", t_an_approved_correction_is_not_held_for_the_week},
            {"a_moved_start_keeps_the_words_of_a_person", t_a_moved_start_keeps_the_words_of_a_person},
            {"nothing_goes_out_before_the_choice", t_nothing_goes_out_before_the_choice},
            {"the_own_words_go_out_with_the_new_time", t_the_own_words_go_out_with_the_new_time},
            {"the_text_of_the_system_is_a_choice", t_the_text_of_the_system_is_a_choice},
            {"a_second_move_keeps_a_correction_that_is_live", t_a_second_move_keeps_a_correction_that_is_live},
            {"a_second_move_keeps_a_correction_nobody_approved_yet", t_a_second_move_keeps_a_correction_nobody_approved_yet},
            {"a_second_move_keeps_a_correction_on_its_way", t_a_second_move_keeps_a_correction_on_its_way},
            {"a_first_send_overtaken_by_a_move_is_told", t_a_first_send_overtaken_by_a_move_is_told},
            {"a_correction_rewritten_before_its_answer_is_told", t_a_correction_rewritten_before_its_answer_is_told},
            {"a_first_send_rewritten_before_its_answer_is_told", t_a_first_send_rewritten_before_its_answer_is_told},
            {"a_new_lineup_while_a_correction_is_on_its_way_is_told", t_a_new_lineup_while_a_correction_is_on_its_way_is_told},
            {"a_second_move_after_the_text_of_the_system_writes_again", t_a_second_move_after_the_text_of_the_system_writes_again},
            {"an_edit_of_a_live_post_is_a_new_draft", t_an_edit_of_a_live_post_is_a_new_draft},
            {"an_edit_of_a_live_post_needs_no_right_to_delete", t_an_edit_of_a_live_post_needs_no_right_to_delete},
            {"an_edit_of_a_live_post_names_the_hand_last", t_an_edit_of_a_live_post_names_the_hand_last},
            {"an_edit_of_an_approved_post_names_the_way", t_an_edit_of_an_approved_post_names_the_way},
            {"a_suggested_text_with_an_unseen_sign_is_refused_by_edit", t_a_suggested_text_with_an_unseen_sign_is_refused_by_edit})
