#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_place_kit.h"

enum { ALERT_BOT = 1, ALERT_SOON = POSTING_BENCH_START_UTC + 50, ALERT_MOVE_S = 3600,
       ALERT_CAN_EDIT = EDITORIAL_CHAN_CAN_EDIT, ALERT_CAN_DELETE = EDITORIAL_CHAN_CAN_DELETE,
       ALERT_CANCELLED = 3, ALERT_HIDDEN = 4 };

static const char ALERT_LIVE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static const char ALERT_SECOND[] =
    "{\"ok\":true,\"result\":{\"message_id\":43,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static const char ALERT_REFUSED[] = "{\"ok\":false,\"error_code\":400,\"description\":\"message can't be deleted\"}";
static const char ALERT_DELETED[] = "{\"ok\":true,\"result\":true}";

static void alert_go_live(ctest_t *test, uint16_t flags) {
    approval_kit_open(test, ALERT_BOT, flags);
    approval_kit_schedule(test, ALERT_BOT, ALERT_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, ALERT_LIVE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void alert_move(ctest_t *test, int64_t start_utc) {
    approval_kit_event(test, start_utc, 1);
    approval_kit_run_to_call(test);
}

static bool alert_says(ctest_t *test, const char *reason, const char *step) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(reason) && approval_kit_says(step);
}

static void alert_send_again(ctest_t *test, uint32_t calls) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Second text"));
}

static void t_a_new_version_is_approved_and_the_alert_ends(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT | ALERT_CAN_DELETE);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK(test, alert_says(test, " reason=the event of a live post changed: its start, from 2027-01-15 12:00 to 2027-01-15 13:00;"
                                 " the old text is still online ",
                           " action=show post_id=10000000000000000000000000000029 do=a new version is ready: look at it with show,"
                           " then approve it"));
    CHECK(test, !approval_kit_says("by hand") && !approval_kit_says("action=withdraw"));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, alert_says(test, "the old text is still online", " do=nothing, the new version is approved and replaces"));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    approval_kit_answer(test, ALERT_LIVE);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
}

static void t_a_second_move_still_names_the_start_that_is_online(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    alert_move(test, APPROVAL_KIT_START + 2 * ALERT_MOVE_S);
    approval_kit_restart(test);
    CHECK(test, alert_says(test, "its start, from 2027-01-15 12:00 to 2027-01-15 14:00", " action=show "));
}

static void alert_look_finds_it(ctest_t *test, uint32_t revision) {
    editorial_pub_live_report report = {.live_utc = ALERT_SOON, .channel = ALERT_BOT, .actor = EDITORIAL_PUB_ACTOR_SYSTEM,
                                        .sender = EDITORIAL_PUB_ACTOR_SYSTEM, .confirmed = 1};
    (void)publications_key(approval_kit_post()->post_id, revision, ALERT_BOT, report.pub_id);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_PUB_LIVE_REPORT, &report, (uint32_t)sizeof report), EVSTEP_DONE);
    approval_kit_run_to_call(test);
}

static bool alert_names_the_change(ctest_t *test) {
    return alert_says(test, " reason=the event of a live post changed", " kind=pub_attention ");
}

static bool alert_is_gone(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return !approval_kit_says("kind=pub_attention");
}

static void alert_own_words_live(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Own words\"") && approval_kit_approve(test));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, ALERT_LIVE);
    CHECK(test, alert_is_gone(test));
}

static void t_a_look_keeps_the_alert_until_the_new_version_is_live(ctest_t *test) {
    uint32_t revision;
    alert_go_live(test, ALERT_CAN_EDIT);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK(test, alert_names_the_change(test));
    alert_look_finds_it(test, 1);
    CHECK(test, alert_names_the_change(test));
    CHECK(test, approval_kit_approve(test));
    revision = approval_kit_post()->revision;
    approval_kit_run_to_call(test);
    CHECK(test, alert_names_the_change(test));
    approval_kit_answer(test, ALERT_LIVE);
    alert_look_finds_it(test, revision);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
}

static void t_the_alert_ends_while_the_event_is_back(ctest_t *test) {
    alert_own_words_live(test);
    alert_move(test, APPROVAL_KIT_START + 2 * ALERT_MOVE_S);
    CHECK(test, alert_names_the_change(test) && approval_kit_says("from 2027-01-15 13:00 to 2027-01-15 14:00"));
    alert_look_finds_it(test, 3);
    CHECK(test, alert_names_the_change(test));
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
    approval_kit_restart(test);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
    alert_move(test, APPROVAL_KIT_START);
    CHECK(test, alert_names_the_change(test) && approval_kit_says("from 2027-01-15 13:00 to 2027-01-15 12:00"));
}

static void t_the_alert_ends_when_the_event_is_as_a_kept_text_knew_it(ctest_t *test) {
    alert_own_words_live(test);
    alert_move(test, APPROVAL_KIT_START + 2 * ALERT_MOVE_S);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Own words at two\"") && approval_kit_approve(test));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, ALERT_LIVE);
    alert_move(test, APPROVAL_KIT_START + 3 * ALERT_MOVE_S);
    CHECK(test, alert_names_the_change(test));
    alert_move(test, APPROVAL_KIT_START + 2 * ALERT_MOVE_S);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
}

static void t_the_alert_stays_when_only_the_start_is_back(ctest_t *test) {
    alert_own_words_live(test);
    alert_move(test, APPROVAL_KIT_START + 2 * ALERT_MOVE_S);
    approval_kit_name(test, "Winter Ball");
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK(test, alert_names_the_change(test));
}

static void alert_drafted_live(ctest_t *test) {
    editorial_route_set rule = place_kit_rule(1, 0);
    approval_kit_open(test, ALERT_BOT, ALERT_CAN_EDIT);
    CHECK_EQ_I64(test, e2e_plain_rule(approval_kit_bench(), ALERT_BOT, 0), EVSTEP_DONE);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    place_kit_drafting_on(test, 1);
    place_kit_route(test, &rule);
    place_kit_event(test, 1, 0, 0);
    CHECK(test, place_kit_drafted_approve(test));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, ALERT_LIVE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void t_a_change_without_a_new_start_names_none(ctest_t *test) {
    alert_drafted_live(test);
    approval_kit_name(test, "Winter Ball");
    approval_kit_run_to_call(test);
    CHECK(test, alert_says(test, " reason=the event of a live post changed; the old text is still online ",
                           " do=a new version is ready: look at it with show, then approve it"));
}

static void t_a_channel_that_cannot_edit_deletes_and_sends_anew(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_DELETE);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK(test, alert_says(test, " to 2027-01-15 13:00; the old text is still online ",
                           " action=reject post_id=10000000000000000000000000000029 do=this channel cannot change a post that is online;"
                           " if the old text is right, or you correct it there by hand, call reject; if it is wrong, call withdraw to take it down,"
                           " then edit, approve and, when the event is public, schedule"));
    CHECK(test, !approval_kit_says("remove it by hand"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    approval_kit_answer(test, ALERT_DELETED);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
    alert_send_again(test, 3);
}

static void alert_send_during_the_deletion(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
}

static void t_a_new_text_during_a_deletion_asks_nobody_to_delete(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_DELETE);
    alert_send_during_the_deletion(test);
    alert_go_live(test, ALERT_CAN_EDIT | ALERT_CAN_DELETE);
    alert_send_during_the_deletion(test);
    approval_kit_answer(test, ALERT_DELETED);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Second text"));
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
}

static void t_a_new_text_before_the_deletion_starts_asks_nobody(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_DELETE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, approval_kit_approve(test));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
}

static void t_a_refused_deletion_is_told_after_a_new_text(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_DELETE);
    alert_send_during_the_deletion(test);
    approval_kit_answer(test, ALERT_REFUSED);
    CHECK(test, alert_says(test, "alerts: 1 ", " kind=pub_attention ") && approval_kit_says("by hand"));
}

static void alert_lose_the_answer(ctest_t *test) {
    static const e2e_answer_spec lost = {.status = 502u, .exchanged = 1u, .body = "{\"bad\":true}"};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void alert_lose_the_deletion(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT | ALERT_CAN_DELETE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    alert_lose_the_answer(test);
    CHECK(test, alert_says(test, "alerts: 1 ", " kind=unknown_gave_up ") && approval_kit_says("answer to a deletion was lost"));
}

static void alert_edit_waits_for_the_answer(ctest_t *test) {
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Third text\""));
    CHECK(test, approval_kit_says("answer to the deletion of this post was lost"));
    CHECK(test, approval_kit_says("delete it by hand; then call resolve with pub_id=") && approval_kit_says(" After that, edit it."));
}

static void alert_asks_for_the_hand(ctest_t *test) {
    CHECK(test, alert_says(test, " action=resolve pub_id=",
                           " do=look at the channel: if the old message is still there, delete it by hand; then call resolve with outcome not_online;"
                           " until then it counts as online"));
    CHECK(test, !approval_kit_says("action=edit"));
    alert_edit_waits_for_the_answer(test);
}

static void alert_asks_to_settle_the_old_one(ctest_t *test) {
    CHECK(test, alert_says(test, " kind=unknown_gave_up ",
                           " do=look at the channel: if the old message is still there, delete it by hand; then call resolve with outcome not_online;"
                           " until then it counts as online "));
    CHECK(test, approval_kit_says(" action=resolve pub_id=") && !approval_kit_says("action=withdraw") && !approval_kit_says("action=edit"));
    alert_edit_waits_for_the_answer(test);
}

static void alert_withdraw_deletes_nothing(ctest_t *test) {
    uint64_t calls = approval_kit_calls();
    (void)approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "");
    CHECK(test, approval_kit_says("Simple has deleted nothing with this call: the old message may still be online."));
    CHECK(test, alert_says(test, "alerts: 1 ", " action=resolve pub_id="));
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, approval_kit_deleted_by_hand(test));
}

static void t_a_new_text_waits_until_a_lost_deletion_is_settled(ctest_t *test) {
    alert_lose_the_deletion(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("state: withdrawn, it is not known whether the message is still on the channel"));
    alert_asks_for_the_hand(test);
    alert_withdraw_deletes_nothing(test);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
    alert_send_again(test, 3);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
    approval_kit_answer(test, ALERT_LIVE);
    approval_kit_restart(test);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
}

static void alert_leave_the_new_text(ctest_t *test, uint8_t state) {
    alert_go_live(test, ALERT_CAN_EDIT | ALERT_CAN_DELETE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    if (state == EDITORIAL_POST_REJECTED_STATE) CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ",\"note\":\"no\""));
    if (state != EDITORIAL_POST_STALE_STATE) return;
    CHECK(test, approval_kit_approve(test));
    approval_kit_event(test, APPROVAL_KIT_START + ALERT_MOVE_S, 1);
}

static void t_the_hand_settles_a_lost_deletion_in_every_state_of_the_text(ctest_t *test) {
    static const uint8_t STATES[] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_REJECTED_STATE};
    for (size_t index = 0; index < 3u; index++) {
        alert_leave_the_new_text(test, STATES[index]);
        alert_lose_the_answer(test);
        CHECK_EQ_U64(test, approval_kit_post()->state, STATES[index]);
        if (STATES[index] == EDITORIAL_POST_STALE_STATE) alert_asks_to_settle_the_old_one(test);
        else alert_asks_for_the_hand(test);
        alert_withdraw_deletes_nothing(test);
        CHECK(test, alert_says(test, "alerts: 0 ", ""));
        CHECK_EQ_U64(test, approval_kit_calls(), 2);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Third text\""));
    }
}

static void alert_old_one_is_gone(ctest_t *test) {
    char args[128];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    char hex[2 * EDITORIAL_ID_BYTES + 1];
    (void)publications_key(approval_kit_post()->post_id, 1, ALERT_BOT, pub_id);
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3, "%02x", pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"not_online\"}", hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
}

static void t_a_new_text_that_went_stale_outlives_a_lost_deletion(ctest_t *test) {
    alert_leave_the_new_text(test, EDITORIAL_POST_STALE_STATE);
    alert_lose_the_answer(test);
    alert_asks_to_settle_the_old_one(test);
    alert_old_one_is_gone(test);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    alert_send_again(test, 3);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
    approval_kit_answer(test, ALERT_SECOND);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
}

static void t_a_deletion_lost_after_a_cancelled_event_is_settled_the_same_way(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT | ALERT_CAN_DELETE);
    approval_kit_event(test, APPROVAL_KIT_START, ALERT_CANCELLED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    alert_lose_the_answer(test);
    approval_kit_event(test, APPROVAL_KIT_START, 1);
    CHECK(test, alert_says(test, " kind=unknown_gave_up ", " action=resolve pub_id="));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    alert_withdraw_deletes_nothing(test);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
}

static void t_a_deletion_lost_after_a_new_text_spares_the_new_one(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT | ALERT_CAN_DELETE);
    alert_send_during_the_deletion(test);
    alert_lose_the_answer(test);
    CHECK(test, alert_says(test, "alerts: 1 ", " kind=unknown_gave_up ") && approval_kit_says(" action=resolve pub_id="));
    CHECK(test, approval_kit_says("do not call withdraw, it takes down the new text"));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_after_the_hand_a_withdraw_takes_the_new_message_down(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT | ALERT_CAN_DELETE);
    alert_send_during_the_deletion(test);
    alert_lose_the_answer(test);
    CHECK(test, approval_kit_deleted_by_hand(test) && approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    approval_kit_answer(test, ALERT_SECOND);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
    CHECK(test, alert_says(test, "", "") && !approval_kit_says(" kind=unknown_gave_up "));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, !approval_kit_says("deleted nothing"));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 4);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "\"message_id\":43"));
}

static void t_a_second_withdraw_hides_no_refused_deletion(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT | ALERT_CAN_DELETE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_answer(test, ALERT_REFUSED);
    CHECK(test, alert_says(test, "alerts: 1 ", " kind=pub_attention ") && approval_kit_says("delete it there by hand"));
}

static void t_a_lost_change_asks_whether_it_is_online(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT | ALERT_CAN_DELETE);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    alert_lose_the_answer(test);
    CHECK(test, alert_says(test, "; it is not known whether the new text is online ", " do=look whether the new text is online and call resolve;"));
    CHECK(test, !approval_kit_says("still online ") && !approval_kit_says("do=nothing"));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, approval_kit_says("the last change of this post may already be online") && approval_kit_says("call resolve with pub_id="));
}

static void t_an_event_that_comes_back_gets_a_new_post(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT | ALERT_CAN_DELETE);
    approval_kit_event(test, APPROVAL_KIT_START, ALERT_CANCELLED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    approval_kit_event(test, APPROVAL_KIT_START, 1);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, approval_kit_approve(test));
    approval_kit_answer(test, ALERT_DELETED);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Second text"));
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
}

static void t_by_hand_only_where_the_channel_can_do_nothing(ctest_t *test) {
    alert_go_live(test, 0);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK(test, alert_says(test, "; the old text is still online ",
                           " do=this channel cannot change a post that is online; if the old text is right, or you correct it there by hand,"
                           " call reject; if it is wrong, call withdraw and do what its answer says; then edit, approve and, when the event is"
                           " public, schedule"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_deleted_by_hand(test));
    alert_send_again(test, 2);
}

static void t_a_hidden_event_leaves_the_choice(ctest_t *test) {
    static const char hidden[] = " reason=the event is hidden in the calendar; its post is still online ";
    alert_go_live(test, ALERT_CAN_DELETE);
    approval_kit_event(test, APPROVAL_KIT_START, ALERT_HIDDEN);
    CHECK(test, alert_says(test, hidden, " do=if it should not stay online, call withdraw to take it down"));
    alert_go_live(test, 0);
    approval_kit_event(test, APPROVAL_KIT_START, ALERT_HIDDEN);
    CHECK(test, alert_says(test, hidden, " do=this channel cannot delete a post; if it should not stay online, remove it by hand"));
}

static void t_a_cancelled_event_is_taken_down_or_named(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_DELETE);
    approval_kit_event(test, APPROVAL_KIT_START, ALERT_CANCELLED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, alert_says(test, "alerts: ", "") && !approval_kit_says("by hand"));
    alert_go_live(test, 0);
    approval_kit_event(test, APPROVAL_KIT_START, ALERT_CANCELLED);
    CHECK(test, alert_says(test, "old post remains live; remove it by hand", " action=resolve "));
}

CTEST_SUITE("posting_live_alert",
            {"a_look_keeps_the_alert_until_the_new_version_is_live", t_a_look_keeps_the_alert_until_the_new_version_is_live},
            {"the_alert_ends_while_the_event_is_back", t_the_alert_ends_while_the_event_is_back},
            {"the_alert_ends_when_the_event_is_as_a_kept_text_knew_it", t_the_alert_ends_when_the_event_is_as_a_kept_text_knew_it},
            {"the_alert_stays_when_only_the_start_is_back", t_the_alert_stays_when_only_the_start_is_back},
            {"a_new_version_is_approved_and_the_alert_ends", t_a_new_version_is_approved_and_the_alert_ends},
            {"a_second_move_still_names_the_start_that_is_online", t_a_second_move_still_names_the_start_that_is_online},
            {"a_change_without_a_new_start_names_none", t_a_change_without_a_new_start_names_none},
            {"a_channel_that_cannot_edit_deletes_and_sends_anew", t_a_channel_that_cannot_edit_deletes_and_sends_anew},
            {"a_new_text_during_a_deletion_asks_nobody_to_delete", t_a_new_text_during_a_deletion_asks_nobody_to_delete},
            {"a_new_text_before_the_deletion_starts_asks_nobody", t_a_new_text_before_the_deletion_starts_asks_nobody},
            {"a_refused_deletion_is_told_after_a_new_text", t_a_refused_deletion_is_told_after_a_new_text},
            {"a_new_text_waits_until_a_lost_deletion_is_settled", t_a_new_text_waits_until_a_lost_deletion_is_settled},
            {"the_hand_settles_a_lost_deletion_in_every_state_of_the_text", t_the_hand_settles_a_lost_deletion_in_every_state_of_the_text},
            {"a_new_text_that_went_stale_outlives_a_lost_deletion", t_a_new_text_that_went_stale_outlives_a_lost_deletion},
            {"a_deletion_lost_after_a_cancelled_event_is_settled_the_same_way", t_a_deletion_lost_after_a_cancelled_event_is_settled_the_same_way},
            {"a_deletion_lost_after_a_new_text_spares_the_new_one", t_a_deletion_lost_after_a_new_text_spares_the_new_one},
            {"after_the_hand_a_withdraw_takes_the_new_message_down", t_after_the_hand_a_withdraw_takes_the_new_message_down},
            {"a_second_withdraw_hides_no_refused_deletion", t_a_second_withdraw_hides_no_refused_deletion},
            {"a_lost_change_asks_whether_it_is_online", t_a_lost_change_asks_whether_it_is_online},
            {"an_event_that_comes_back_gets_a_new_post", t_an_event_that_comes_back_gets_a_new_post},
            {"by_hand_only_where_the_channel_can_do_nothing", t_by_hand_only_where_the_channel_can_do_nothing},
            {"a_hidden_event_leaves_the_choice", t_a_hidden_event_leaves_the_choice},
            {"a_cancelled_event_is_taken_down_or_named", t_a_cancelled_event_is_taken_down_or_named})
