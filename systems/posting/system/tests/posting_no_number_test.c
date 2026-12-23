#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { NO_NUMBER_BOT = 1, NO_NUMBER_FLAGS = 3, NO_NUMBER_DAY_S = 86400, NO_NUMBER_SEEN_BYTES = 17 };

typedef struct no_number_report {
    editorial_pub_live_report fact;
    char number[NO_NUMBER_SEEN_BYTES + 1];
} no_number_report;

static const char NO_NUMBER_WORDS[] = "Simple cannot change the post that is online, because its number is not known.";
static const char NO_NUMBER_ONLINE[] = ",\"outcome\":\"online\"";
static const char NO_NUMBER_GIVEN[] = ",\"outcome\":\"online\",\"message\":\"42\"";
static const char NO_NUMBER_GONE[] = ",\"outcome\":\"not_online\"";
static const char NO_NUMBER_NOTHING[] = "Simple has deleted nothing: the number of this message was typed by hand or found by a look";
static const char NO_NUMBER_LEFT[] = "Simple has changed nothing";
static const char NO_NUMBER_AGAIN[] = ",\"outcome\":\"send_again\"";

static void no_number_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
}

static void no_number_name_of(uint32_t revision, char hex[33]) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    (void)publications_key(approval_kit_post()->post_id, revision, NO_NUMBER_BOT, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
}

static void no_number_name(char hex[33]) {
    no_number_name_of(1u, hex);
}

static bool no_number_resolve_of(ctest_t *test, uint32_t revision, const char *more) {
    char args[160];
    char hex[33];
    no_number_name_of(revision, hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static bool no_number_resolve(ctest_t *test, const char *more) {
    return no_number_resolve_of(test, 1u, more);
}

static bool no_number_alert(ctest_t *test, const char *words) {
    return approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(words);
}

static bool no_number_both(const char *first, const char *second) {
    return approval_kit_says(first) && approval_kit_says(second);
}

static bool no_number_not(const char *said, const char *unsaid) {
    return approval_kit_says(said) && !approval_kit_says(unsaid);
}

static bool no_number_answers(ctest_t *test, const char *rest, const char *said) {
    return no_number_resolve(test, rest) && approval_kit_says(said);
}

static bool no_number_refuses(ctest_t *test, const char *rest, const char *said) {
    return !no_number_resolve(test, rest) && approval_kit_says(said);
}

static void no_number_lose(ctest_t *test) {
    static const e2e_answer_spec lost = {.status = 502u, .outcome = 0u, .exchanged = 1u, .body = "{\"bad\":true}"};
    approval_kit_open(test, NO_NUMBER_BOT, NO_NUMBER_FLAGS);
    approval_kit_schedule(test, NO_NUMBER_BOT, POSTING_BENCH_START_UTC + 60);
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    no_number_wait(test);
}

static bool no_number_shows_the_way_out(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("state: withdrawn"));
    return approval_kit_says("state: withdrawn, as far as Simple knows the message is still on the channel: look first whether message 42 is this post,") &&
           approval_kit_says(" Then delete it there by hand and call withdraw again\n");
}

static void no_number_by_hand_only(ctest_t *test) {
    approval_kit_restart(test);
    no_number_wait(test);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "/deleteMessage"));
    CHECK(test, no_number_alert(test, "remove it by hand"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    no_number_wait(test);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "/deleteMessage"));
    CHECK(test, no_number_alert(test, "alerts: 0 "));
}

static void no_number_live(ctest_t *test) {
    no_number_lose(test);
    CHECK(test, no_number_resolve(test, NO_NUMBER_ONLINE));
    CHECK(test, approval_kit_says("Its number is not known, so Simple cannot change or delete it."));
    no_number_wait(test);
}

static void no_number_moved(ctest_t *test) {
    no_number_live(test);
    approval_kit_event(test, APPROVAL_KIT_START + NO_NUMBER_DAY_S, 1);
    no_number_wait(test);
    CHECK_EQ_U64(test, approval_kit_post()->revision, 2);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_DRAFT);
}

static void no_number_no_other_step(ctest_t *test) {
    CHECK(test, !approval_kit_says(" action=approve"));
    CHECK(test, !approval_kit_says(" action=show"));
}

static void t_no_number_every_answer_leads_to_resolve(ctest_t *test) {
    char hex[33];
    char step[64];
    no_number_moved(test);
    no_number_name(hex);
    (void)snprintf(step, sizeof step, " action=resolve pub_id=%s", hex);
    CHECK(test, no_number_alert(test, step));
    no_number_no_other_step(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(step));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(NO_NUMBER_WORDS));
    CHECK(test, no_number_not(hex, "changes the post that is live"));
    CHECK(test, !approval_kit_approve(test) && approval_kit_says("Not approved: Simple cannot change the post that is online"));
    CHECK(test, approval_kit_says("call resolve with pub_id="));
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_DRAFT);
}

static void t_no_number_resolve_names_both_ways(ctest_t *test) {
    no_number_moved(test);
    CHECK(test, no_number_resolve(test, ""));
    CHECK(test, no_number_both("is online on ", "its number is not known"));
    CHECK(test, no_number_both("outcome \"online\" and its message number or url", "delete it by hand"));
    CHECK(test, no_number_both("outcome \"not_online\"", "goes out as a new post"));
    CHECK(test, no_number_refuses(test, NO_NUMBER_ONLINE, "only its number is missing"));
    CHECK(test, no_number_refuses(test, NO_NUMBER_AGAIN, "only its number is missing"));
    CHECK(test, no_number_alert(test, " action=resolve pub_id="));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void no_number_names_the_change(ctest_t *test) {
    char hex[33];
    char step[64];
    no_number_name_of(2u, hex);
    (void)snprintf(step, sizeof step, " action=resolve pub_id=%s", hex);
    CHECK(test, no_number_alert(test, step) && approval_kit_says(NO_NUMBER_LEFT));
    CHECK(test, no_number_both(" do=look first whether message 42 is this post,", ". Then correct the text there by hand"
                                 " (also the date and time, if the channel shows them), then call resolve with"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && no_number_both(step, NO_NUMBER_LEFT));
}

static void no_number_corrected_by_hand(ctest_t *test) {
    no_number_names_the_change(test);
    CHECK(test, no_number_resolve_of(test, 2u, "") && no_number_both("Look first whether message 42 is this post;", "leave that message alone and find"));
    CHECK(test, !no_number_resolve_of(test, 2u, NO_NUMBER_GONE) && approval_kit_says("so Simple did not change it"));
    CHECK(test, no_number_resolve_of(test, 2u, NO_NUMBER_ONLINE) && approval_kit_says("the text was corrected by hand"));
    approval_kit_restart(test);
    no_number_wait(test);
    CHECK(test, no_number_alert(test, "alerts: 0 "));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void no_number_approve_by_hand(ctest_t *test) {
    CHECK(test, approval_kit_approve(test) && no_number_not(NO_NUMBER_LEFT, "changes the post that is live"));
    no_number_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_no_number_the_given_number_leaves_the_change_to_a_person(ctest_t *test) {
    no_number_moved(test);
    CHECK(test, no_number_resolve(test, NO_NUMBER_GIVEN));
    CHECK(test, no_number_both("message 42", "approve the new text. Look first whether message 42 is this post;"));
    no_number_wait(test);
    CHECK(test, no_number_alert(test, " action=approve "));
    CHECK(test, !approval_kit_says(" action=resolve "));
    no_number_approve_by_hand(test);
    no_number_corrected_by_hand(test);
}

static void no_number_goes_out(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void no_number_alert_names_the_plan(ctest_t *test) {
    CHECK(test, no_number_alert(test, "alert kind=approval_lost"));
    CHECK(test, !approval_kit_says("still online"));
    CHECK(test, no_number_not("alerts: 1 ", "kind=draft_wait"));
}

static void t_no_number_deleted_by_hand_the_text_goes_out_anew(ctest_t *test) {
    no_number_moved(test);
    CHECK(test, no_number_resolve(test, NO_NUMBER_GONE));
    CHECK(test, approval_kit_says("approve the new text and schedule it: it goes out as a new post."));
    no_number_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, no_number_refuses(test, NO_NUMBER_GIVEN, "somebody settled it already"));
    no_number_alert_names_the_plan(test);
    CHECK(test, approval_kit_approve(test) && !approval_kit_says("changes the post that is live"));
    no_number_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, no_number_alert(test, " action=schedule "));
    CHECK(test, !approval_kit_says(" 1970 "));
    no_number_goes_out(test);
    CHECK(test, no_number_alert(test, "alerts: 0 "));
}

static void t_no_number_a_withdrawal_opens_no_second_post(ctest_t *test) {
    no_number_moved(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    no_number_wait(test);
    CHECK(test, no_number_refuses(test, NO_NUMBER_GONE, "then call withdraw once more"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Own words\""));
    CHECK(test, !approval_kit_approve(test) && approval_kit_says(NO_NUMBER_WORDS));
    CHECK(test, no_number_resolve(test, NO_NUMBER_GONE) && approval_kit_approve(test));
    no_number_goes_out(test);
}

static void t_no_number_nothing_waits_nothing_is_closed(ctest_t *test) {
    no_number_live(test);
    CHECK(test, no_number_refuses(test, NO_NUMBER_GONE, "no new text"));
    CHECK(test, no_number_alert(test, "alerts: 0 "));
    CHECK(test, no_number_answers(test, NO_NUMBER_GIVEN, "message 42"));
    CHECK(test, !no_number_resolve(test, NO_NUMBER_GIVEN));
}

static void t_no_number_a_typed_number_is_never_deleted(ctest_t *test) {
    no_number_lose(test);
    CHECK(test, no_number_answers(test, NO_NUMBER_GIVEN, "Simple does not change or delete it, because its number was typed by hand or found by a look"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says(NO_NUMBER_NOTHING));
    no_number_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    no_number_by_hand_only(test);
}

static void no_number_seen(ctest_t *test) {
    no_number_report report = {.fact = {.live_utc = POSTING_BENCH_START_UTC + 9000, .remote_id_bytes = NO_NUMBER_SEEN_BYTES, .confirmed = 1u,
                                        .channel = NO_NUMBER_BOT, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .sender = EDITORIAL_PUB_ACTOR_SYSTEM},
                               .number = "-1009998887776:42"};
    uint32_t bytes = (uint32_t)(offsetof(no_number_report, number) + NO_NUMBER_SEEN_BYTES);
    (void)publications_key(approval_kit_post()->post_id, 1u, NO_NUMBER_BOT, report.fact.pub_id);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_PUB_LIVE_REPORT, &report, bytes), EVSTEP_DONE);
    no_number_wait(test);
}

static void t_no_number_a_look_does_not_make_a_typed_number_ours(ctest_t *test) {
    no_number_lose(test);
    CHECK(test, no_number_resolve(test, NO_NUMBER_GIVEN));
    no_number_seen(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says(NO_NUMBER_NOTHING));
    no_number_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    no_number_by_hand_only(test);
}

static void t_no_number_a_number_typed_after_the_withdrawal_is_never_deleted(ctest_t *test) {
    no_number_lose(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, no_number_answers(test, NO_NUMBER_GIVEN, "does not delete a message whose number was typed"));
    no_number_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    no_number_by_hand_only(test);
}

static void t_no_number_a_correction_does_not_open_the_deletion(ctest_t *test) {
    no_number_moved(test);
    CHECK(test, no_number_resolve(test, NO_NUMBER_GIVEN));
    no_number_approve_by_hand(test);
    no_number_corrected_by_hand(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says(NO_NUMBER_NOTHING));
    no_number_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    no_number_by_hand_only(test);
}

static void t_no_number_the_next_text_is_left_to_a_person_too(ctest_t *test) {
    no_number_moved(test);
    CHECK(test, no_number_resolve(test, NO_NUMBER_GIVEN));
    no_number_approve_by_hand(test);
    no_number_corrected_by_hand(test);
    approval_kit_event(test, APPROVAL_KIT_START + 2 * NO_NUMBER_DAY_S, 1);
    no_number_wait(test);
    CHECK(test, no_number_alert(test, " Then change the message there by hand"));
    no_number_approve_by_hand(test);
    CHECK(test, no_number_alert(test, "alerts: 1 ") && no_number_both(" action=resolve pub_id=", NO_NUMBER_LEFT));
}

static void t_no_number_a_change_that_is_not_made_ends_with_the_withdrawal(ctest_t *test) {
    no_number_moved(test);
    CHECK(test, no_number_resolve(test, NO_NUMBER_GIVEN));
    no_number_approve_by_hand(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says(NO_NUMBER_NOTHING));
    CHECK(test, !no_number_resolve_of(test, 2u, NO_NUMBER_ONLINE));
    no_number_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    no_number_by_hand_only(test);
}

static void t_no_number_a_new_text_after_a_typed_number_goes_out_anew(ctest_t *test) {
    no_number_lose(test);
    CHECK(test, no_number_resolve(test, NO_NUMBER_GIVEN));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, !approval_kit_says("takes it down") && no_number_both("Simple does not change or delete it", "withdraw once more"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    no_number_by_hand_only(test);
    approval_kit_event(test, APPROVAL_KIT_START + NO_NUMBER_DAY_S, 1);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\"") && approval_kit_approve(test));
    no_number_goes_out(test);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Second text"));
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
}

static void no_number_says_the_steps(ctest_t *test) {
    CHECK(test, no_number_both("Look first whether message 42 is this post;", "Then delete it there by hand and call withdraw once more."));
    CHECK(test, approval_kit_says(" After that, edit it."));
}

static void t_no_number_a_new_text_before_the_hand_deleted_it_opens_no_second_post(ctest_t *test) {
    no_number_lose(test);
    CHECK(test, no_number_resolve(test, NO_NUMBER_GIVEN));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    no_number_says_the_steps(test);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_WITHDRAWN_STATE);
    CHECK(test, no_number_shows_the_way_out(test));
    no_number_by_hand_only(test);
    CHECK(test, !no_number_shows_the_way_out(test));
    approval_kit_event(test, APPROVAL_KIT_START + NO_NUMBER_DAY_S, 1);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\"") && approval_kit_approve(test));
    no_number_goes_out(test);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
}

CTEST_SUITE("posting_no_number",
            {"every_answer_leads_to_resolve", t_no_number_every_answer_leads_to_resolve},
            {"resolve_names_both_ways", t_no_number_resolve_names_both_ways},
            {"the_given_number_leaves_the_change_to_a_person", t_no_number_the_given_number_leaves_the_change_to_a_person},
            {"deleted_by_hand_the_text_goes_out_anew", t_no_number_deleted_by_hand_the_text_goes_out_anew},
            {"a_withdrawal_opens_no_second_post", t_no_number_a_withdrawal_opens_no_second_post},
            {"nothing_waits_nothing_is_closed", t_no_number_nothing_waits_nothing_is_closed},
            {"a_typed_number_is_never_deleted", t_no_number_a_typed_number_is_never_deleted},
            {"a_number_typed_after_the_withdrawal_is_never_deleted", t_no_number_a_number_typed_after_the_withdrawal_is_never_deleted},
            {"a_look_does_not_make_a_typed_number_ours", t_no_number_a_look_does_not_make_a_typed_number_ours},
            {"a_correction_does_not_open_the_deletion", t_no_number_a_correction_does_not_open_the_deletion},
            {"the_next_text_is_left_to_a_person_too", t_no_number_the_next_text_is_left_to_a_person_too},
            {"a_change_that_is_not_made_ends_with_the_withdrawal", t_no_number_a_change_that_is_not_made_ends_with_the_withdrawal},
            {"a_new_text_after_a_typed_number_goes_out_anew", t_no_number_a_new_text_after_a_typed_number_goes_out_anew},
            {"a_new_text_before_the_hand_deleted_it_opens_no_second_post", t_no_number_a_new_text_before_the_hand_deleted_it_opens_no_second_post})
