#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { REFUSED_BOT = 1, REFUSED_SOON = POSTING_BENCH_START_UTC + 50, REFUSED_MOVE_S = 3600, REFUSED_LATER_S = 86400, REFUSED_ID = 32, REFUSED_BEGUN_S = 12000,
       REFUSED_REST_S = 7200,
       REFUSED_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

static const char REFUSED_ONLINE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char REFUSED_DELETED[] = "{\"ok\":true,\"result\":true}";
static const char REFUSED_NO_RIGHT[] = "{\"ok\":false,\"error_code\":403,\"description\":\"Forbidden: not enough rights\"}";
static const char REFUSED_TOO_OLD[] = "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message can't be deleted\"}";
static char refused_pub[REFUSED_ID + 1];
static const char REFUSED_NO_KEY[] = "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}";

static void refused_answer(ctest_t *test, uint16_t status, const char *body) {
    e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void refused_go_live(ctest_t *test) {
    approval_kit_open(test, REFUSED_BOT, REFUSED_CAN_BOTH);
    approval_kit_schedule(test, REFUSED_BOT, REFUSED_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, REFUSED_ONLINE);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void refused_withdraw(ctest_t *test, uint32_t calls) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void refused_deletion(ctest_t *test, uint16_t status, const char *body) {
    refused_go_live(test);
    refused_withdraw(test, 2);
    refused_answer(test, status, body);
}

static bool refused_alerts_say(ctest_t *test, const char *count, const char *reason, const char *step) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(count) && approval_kit_says(reason) && approval_kit_says(step);
}

static bool refused_show_says(ctest_t *test, const char *reason, const char *step) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    return approval_kit_says("\nrefused: ") && approval_kit_says(reason) && approval_kit_says(step);
}

static bool refused_names_the_message(ctest_t *test) {
    return refused_alerts_say(test, "alerts: 1 ", " kind=pub_attention ",
                              " reason=still online, to be deleted there by hand: the channel refused to delete it ") &&
           approval_kit_says(" action=resolve pub_id=") &&
           approval_kit_says(" do=delete it there by hand, then call resolve with outcome not_online; until then it counts as online ");
}

static void refused_sends_the_new_text(ctest_t *test, uint32_t calls) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Second text"));
}

static void refused_post_again(ctest_t *test, uint32_t calls) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, approval_kit_approve(test));
    refused_sends_the_new_text(test, calls);
}

static void refused_waits_for_the_hand(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\"") && approval_kit_approve(test));
    CHECK(test, refused_alerts_say(test, "alerts: 1 ", " action=resolve pub_id=",
                                   " do=delete the old message there by hand, then call resolve with outcome not_online; do not call withdraw,"
                                   " it takes down the new text "));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, approval_kit_deleted_by_hand(test));
}

static void t_refused_deletion_names_the_message_and_the_channel_goes_on(ctest_t *test) {
    static const uint16_t statuses[] = {403u, 400u};
    static const char *const bodies[] = {REFUSED_NO_RIGHT, REFUSED_TOO_OLD};
    for (size_t index = 0; index < 2u; index++) {
        refused_deletion(test, statuses[index], bodies[index]);
        CHECK(test, refused_names_the_message(test));
        CHECK_EQ_U64(test, approval_kit_count(CHANNELS_ALERT), 0);
        refused_waits_for_the_hand(test);
        refused_sends_the_new_text(test, 3);
        approval_kit_answer(test, REFUSED_ONLINE);
        CHECK(test, refused_alerts_say(test, "alerts: 0 ", "", ""));
    }
}

static void t_refused_deletion_is_not_repeated_by_itself(ctest_t *test) {
    refused_deletion(test, 403u, REFUSED_NO_RIGHT);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, REFUSED_LATER_S), EVSTEP_DONE);
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, refused_names_the_message(test));
    CHECK(test, refused_show_says(test, "the channel refused to delete it", " action=resolve pub_id="));
    refused_withdraw(test, 3);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/deleteMessage"));
}

static void refused_ask_again(ctest_t *test) {
    refused_deletion(test, 403u, REFUSED_NO_RIGHT);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says("The channel is asked once more to delete the message."));
    CHECK(test, refused_alerts_say(test, "alerts: 1 ", " action=show ", " do=nothing, the channel is asked once more to delete it "));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
}

static void t_refused_deletion_that_runs_is_never_closed(ctest_t *test) {
    refused_ask_again(test);
    refused_withdraw(test, 3);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says("Wait: the message is being deleted. `alerts` says so if that fails."));
    CHECK(test, !approval_kit_says("Simple has deleted nothing"));
    CHECK(test, refused_alerts_say(test, "alerts: 1 ", " action=show ", " do=nothing, the channel is asked once more to delete it "));
    refused_answer(test, 403u, REFUSED_NO_RIGHT);
    CHECK(test, refused_names_the_message(test));
}

static void t_refused_deletion_repeated_by_withdraw_ends_the_alert(ctest_t *test) {
    refused_ask_again(test);
    approval_kit_answer(test, REFUSED_DELETED);
    CHECK(test, refused_alerts_say(test, "alerts: 0 ", "", ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("still on the channel") &&
                    !approval_kit_says("refused: "));
}

static void refused_only_the_hand_closes(ctest_t *test) {
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("call resolve with pub_id="));
    CHECK(test, refused_alerts_say(test, "alerts: 1 ", " action=resolve pub_id=", ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    CHECK(test, approval_kit_deleted_by_hand(test) && refused_alerts_say(test, "alerts: 0 ", "", ""));
}

static void t_refused_deletion_twice_is_closed_by_the_person(ctest_t *test) {
    refused_ask_again(test);
    refused_answer(test, 403u, REFUSED_NO_RIGHT);
    CHECK(test, refused_names_the_message(test));
    refused_only_the_hand_closes(test);
}

static void t_refused_deletion_whose_repeat_is_lost_asks_for_the_look(ctest_t *test) {
    refused_ask_again(test);
    refused_answer(test, 502u, "{\"bad\":true}");
    CHECK(test, refused_alerts_say(test, " kind=unknown_gave_up ", " action=resolve pub_id=",
                                   "look at the channel: if the old message is still there, delete it by hand"));
    refused_only_the_hand_closes(test);
}

static void refused_move_and_refuse(ctest_t *test) {
    approval_kit_event(test, APPROVAL_KIT_START + REFUSED_MOVE_S, 1);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    refused_answer(test, 403u, REFUSED_NO_RIGHT);
}

static void refused_change(ctest_t *test) {
    refused_go_live(test);
    refused_move_and_refuse(test);
}

static void refused_read_pub(ctest_t *test) {
    const char *found = strstr(approval_kit_reply(), " action=resolve pub_id=");
    CHECK(test, found != NULL);
    memset(refused_pub, 0, sizeof refused_pub);
    if (found != NULL) memcpy(refused_pub, found + strlen(" action=resolve pub_id="), REFUSED_ID);
}

static void refused_first_pub(void) {
    const posts_entry *post = approval_kit_post();
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    (void)publications_key(post->post_id, post->revision, REFUSED_BOT, pub_id);
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(refused_pub + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
}

static bool refused_names_both_ways(ctest_t *test) {
    bool named = refused_alerts_say(test, "alerts: 1 ", " reason=the channel refused to change it: the old text is still online, unless the message is gone ",
                                    " do=correct the text there by hand, then call resolve with outcome \"online\"; or call withdraw to take"
                                    " it down, then edit, approve and schedule it: it goes out as a new post ");
    refused_read_pub(test);
    return named;
}

static bool refused_resolve(ctest_t *test, const char *outcome) {
    static char args[128];
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", refused_pub, outcome);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void t_refused_change_names_the_old_text_and_leads_to_a_new_post(ctest_t *test) {
    refused_change(test);
    CHECK(test, refused_names_both_ways(test));
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_ALERT), 0);
    refused_withdraw(test, 3);
    approval_kit_answer(test, REFUSED_DELETED);
    CHECK(test, refused_alerts_say(test, "alerts: 0 ", "", ""));
    refused_post_again(test, 4);
}

static void t_refused_change_corrected_by_hand_counts_as_online(ctest_t *test) {
    refused_change(test);
    CHECK(test, refused_names_both_ways(test));
    CHECK(test, refused_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, approval_kit_says("Noted: the text was corrected by hand on ") && approval_kit_says(" Simple sends nothing. It is still message 42."));
    CHECK(test, refused_alerts_say(test, "alerts: 0 ", "", ""));
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, refused_alerts_say(test, "alerts: 0 ", "", ""));
    CHECK(test, !refused_resolve(test, ",\"outcome\":\"online\""));
}

static void t_refused_change_corrected_by_hand_is_followed_and_taken_down(ctest_t *test) {
    refused_change(test);
    CHECK(test, refused_names_both_ways(test) && refused_resolve(test, ",\"outcome\":\"online\""));
    approval_kit_event(test, APPROVAL_KIT_START + 2 * REFUSED_MOVE_S, 1);
    approval_kit_run_to_call(test);
    CHECK(test, refused_alerts_say(test, "alerts: 2 ", " kind=pub_attention ", " reason=the event of a live post changed"));
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessageCaption"));
    approval_kit_answer(test, REFUSED_ONLINE);
    CHECK(test, refused_alerts_say(test, "alerts: 0 ", "", ""));
    refused_withdraw(test, 4);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/deleteMessage"));
}

static void t_refused_change_is_named_by_show(ctest_t *test) {
    refused_change(test);
    CHECK(test, refused_show_says(test, "the channel refused to change it", " action=resolve pub_id="));
}

static void t_refused_change_corrected_by_hand_is_still_deleted_by_simple(ctest_t *test) {
    refused_change(test);
    CHECK(test, refused_names_both_ways(test) && refused_resolve(test, ",\"outcome\":\"online\""));
    refused_withdraw(test, 3);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/deleteMessage"));
    approval_kit_answer(test, REFUSED_DELETED);
    CHECK(test, refused_alerts_say(test, "alerts: 0 ", "", ""));
}

static void t_refused_change_takes_no_other_answer_than_online(ctest_t *test) {
    refused_change(test);
    CHECK(test, refused_names_both_ways(test));
    CHECK(test, !refused_resolve(test, ",\"outcome\":\"not_online\"") && approval_kit_says("the channel refused this change"));
    CHECK(test, !refused_resolve(test, ",\"outcome\":\"send_again\"") && approval_kit_says("the channel refused this change"));
    CHECK(test, !refused_resolve(test, ",\"outcome\":\"online\",\"message\":\"43\""));
    CHECK(test, refused_resolve(test, "") && approval_kit_says("correct it there by hand"));
    CHECK(test, refused_names_both_ways(test));
}

static void t_refused_change_is_closed_for_resolve_once_the_post_is_withdrawn(ctest_t *test) {
    refused_change(test);
    CHECK(test, refused_names_both_ways(test));
    refused_withdraw(test, 3);
    CHECK(test, !refused_resolve(test, ",\"outcome\":\"online\""));
    refused_answer(test, 403u, REFUSED_NO_RIGHT);
    CHECK(test, !refused_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, refused_names_the_message(test));
}

static void t_refused_change_on_a_channel_that_cannot_delete_names_the_hand_twice(ctest_t *test) {
    approval_kit_open(test, REFUSED_BOT, EDITORIAL_CHAN_CAN_EDIT);
    approval_kit_schedule(test, REFUSED_BOT, REFUSED_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, REFUSED_ONLINE);
    refused_move_and_refuse(test);
    CHECK(test, refused_alerts_say(test, "alerts: 1 ", " action=resolve pub_id=",
                                   " do=correct the text there by hand, then call resolve with outcome \"online\"; or delete it there by hand,"
                                   " call withdraw and do what its answer says, then edit, approve and schedule it: it goes out as a new post "));
}

static void t_refused_change_after_the_event_began_names_no_new_post(ctest_t *test) {
    refused_change(test);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, REFUSED_BEGUN_S), EVSTEP_DONE);
    CHECK(test, refused_alerts_say(test, "alerts: 1 ", " action=resolve pub_id=",
                                   " do=correct the text there by hand, then call resolve with outcome \"online\"; or call withdraw to take"
                                   " it down message=42 date="));
    refused_read_pub(test);
    CHECK(test, refused_resolve(test, ",\"outcome\":\"online\"") && refused_alerts_say(test, "alerts: 0 ", "", ""));
}

static void t_refused_change_is_no_alert_when_the_event_is_over(ctest_t *test) {
    refused_change(test);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, REFUSED_BEGUN_S), EVSTEP_DONE);
    CHECK(test, refused_alerts_say(test, "alerts: 1 ", " action=resolve pub_id=", ""));
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, REFUSED_REST_S), EVSTEP_DONE);
    CHECK(test, refused_alerts_say(test, "alerts: 0 ", "", ""));
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_refused_first_post_never_counts_as_online(ctest_t *test) {
    approval_kit_open(test, REFUSED_BOT, REFUSED_CAN_BOTH);
    approval_kit_schedule(test, REFUSED_BOT, REFUSED_SOON);
    approval_kit_run_to_call(test);
    refused_answer(test, 400u, REFUSED_TOO_OLD);
    refused_first_pub();
    CHECK(test, !refused_resolve(test, ",\"outcome\":\"online\"") && approval_kit_says("Nothing changed: it is known how this publication ended"));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 0);
}

static void t_refused_change_and_deletion_name_the_hand(ctest_t *test) {
    refused_change(test);
    refused_withdraw(test, 3);
    refused_answer(test, 403u, REFUSED_NO_RIGHT);
    CHECK(test, refused_names_the_message(test));
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_ALERT), 0);
}

static void t_refused_key_halts_and_names_the_message_still_online(ctest_t *test) {
    refused_deletion(test, 401u, REFUSED_NO_KEY);
    CHECK(test, refused_alerts_say(test, "alerts: 1 ", " kind=channel_halted ",
                                   " reason=the key is wrong or has expired; the message of this post is still online, its deletion waits "));
    CHECK(test, approval_kit_says(" action=switch_set channel=1 do=put the right key in place, then switch the channel on again;"
                                  " the deletion of the message then runs by itself "));
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), REFUSED_BOT, 1u), EVSTEP_DONE);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    approval_kit_answer(test, REFUSED_DELETED);
    CHECK(test, refused_alerts_say(test, "alerts: 0 ", "", ""));
}

static void t_refused_post_still_halts_the_channel(ctest_t *test) {
    approval_kit_open(test, REFUSED_BOT, REFUSED_CAN_BOTH);
    approval_kit_schedule(test, REFUSED_BOT, REFUSED_SOON);
    approval_kit_run_to_call(test);
    refused_answer(test, 403u, REFUSED_NO_RIGHT);
    CHECK(test, refused_alerts_say(test, "alerts: 1 ", " kind=channel_halted ", " reason=no right to post there "));
    CHECK(test, !approval_kit_says("still online"));
}

CTEST_SUITE("posting_refused_system",
            {"deletion_names_the_message_and_the_channel_goes_on", t_refused_deletion_names_the_message_and_the_channel_goes_on},
            {"deletion_is_not_repeated_by_itself", t_refused_deletion_is_not_repeated_by_itself},
            {"deletion_that_runs_is_never_closed", t_refused_deletion_that_runs_is_never_closed},
            {"deletion_repeated_by_withdraw_ends_the_alert", t_refused_deletion_repeated_by_withdraw_ends_the_alert},
            {"deletion_twice_is_closed_by_the_person", t_refused_deletion_twice_is_closed_by_the_person},
            {"deletion_whose_repeat_is_lost_asks_for_the_look", t_refused_deletion_whose_repeat_is_lost_asks_for_the_look},
            {"change_names_the_old_text_and_leads_to_a_new_post", t_refused_change_names_the_old_text_and_leads_to_a_new_post},
            {"change_corrected_by_hand_counts_as_online", t_refused_change_corrected_by_hand_counts_as_online},
            {"change_corrected_by_hand_is_followed_and_taken_down", t_refused_change_corrected_by_hand_is_followed_and_taken_down},
            {"change_corrected_by_hand_is_still_deleted_by_simple", t_refused_change_corrected_by_hand_is_still_deleted_by_simple},
            {"change_takes_no_other_answer_than_online", t_refused_change_takes_no_other_answer_than_online},
            {"change_is_closed_for_resolve_once_withdrawn", t_refused_change_is_closed_for_resolve_once_the_post_is_withdrawn},
            {"change_on_a_channel_that_cannot_delete_names_the_hand_twice", t_refused_change_on_a_channel_that_cannot_delete_names_the_hand_twice},
            {"change_is_named_by_show", t_refused_change_is_named_by_show},
            {"change_after_the_event_began_names_no_new_post", t_refused_change_after_the_event_began_names_no_new_post},
            {"change_is_no_alert_when_the_event_is_over", t_refused_change_is_no_alert_when_the_event_is_over},
            {"first_post_never_counts_as_online", t_refused_first_post_never_counts_as_online},
            {"change_and_deletion_name_the_hand", t_refused_change_and_deletion_name_the_hand},
            {"key_halts_and_names_the_message_still_online", t_refused_key_halts_and_names_the_message_still_online},
            {"post_still_halts_the_channel", t_refused_post_still_halts_the_channel})
