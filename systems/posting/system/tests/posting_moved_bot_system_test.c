#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { MOVED_BOT = 1, MOVED_BOT_SOON = POSTING_BENCH_START_UTC + 50, MOVED_BOT_LATER_S = 3600,
       MOVED_BOT_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

static const char MOVED_BOT_ONE[] = "@example_one";
static const char MOVED_BOT_OTHER[] = "@example_other";
static const char MOVED_BOT_ANSWER[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"username\":\"Example_One\",\"type\":\"channel\"}}}";
static const char MOVED_BOT_OTHER_CHAT[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1005556667778,\"username\":\"example_other\",\"type\":\"channel\"}}}";
static const char MOVED_BOT_OTHER_MESSAGE[] =
    "{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"username\":\"example_one\",\"type\":\"channel\"}}}";
static const char MOVED_BOT_DELETED[] = "{\"ok\":true,\"result\":true}";
static const char MOVED_BOT_ALERT[] = " reason=still online, to be deleted there by hand: this channel has another destination since it went out ";
static const char MOVED_BOT_UNCHANGED[] = " reason=Simple has changed nothing: the old post is still online, so the new text was not sent ";

static void moved_bot_send(ctest_t *test, const char *chat, const char *answer) {
    approval_kit_open(test, MOVED_BOT, MOVED_BOT_CAN_BOTH);
    if (chat != NULL) approval_kit_set_place(test, chat);
    approval_kit_schedule(test, MOVED_BOT, MOVED_BOT_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, answer);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void moved_bot_no_call_leaves(ctest_t *test, uint32_t calls) {
    approval_kit_run_to_call(test);
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void moved_bot_change(ctest_t *test) {
    approval_kit_event(test, APPROVAL_KIT_START + MOVED_BOT_LATER_S, 1);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_approve(test));
}

static void moved_bot_alert_says(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 1 "));
    CHECK(test, approval_kit_says(words));
}

static void moved_bot_withdraw_says(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says(words));
}

static void moved_bot_only_the_hand_closes(ctest_t *test) {
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("call resolve with pub_id="));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1 "));
    CHECK(test, approval_kit_deleted_by_hand(test));
}

static void t_moved_bot_live_post_is_not_deleted_in_the_new_chat(ctest_t *test) {
    moved_bot_send(test, NULL, MOVED_BOT_ANSWER);
    approval_kit_move_place(test);
    moved_bot_withdraw_says(test, "");
    moved_bot_no_call_leaves(test, 1);
    moved_bot_alert_says(test, MOVED_BOT_ALERT);
}

static void t_moved_bot_live_post_is_not_changed_in_the_new_chat(ctest_t *test) {
    moved_bot_send(test, NULL, MOVED_BOT_ANSWER);
    approval_kit_move_place(test);
    moved_bot_change(test);
    moved_bot_no_call_leaves(test, 1);
    moved_bot_alert_says(test, MOVED_BOT_UNCHANGED);
}

static void moved_bot_wait_and_move(ctest_t *test) {
    moved_bot_send(test, MOVED_BOT_ONE, MOVED_BOT_ANSWER);
    moved_bot_withdraw_says(test, "");
    approval_kit_set_place(test, MOVED_BOT_OTHER);
}

static void t_moved_bot_waiting_deletion_never_leaves_for_the_new_chat(ctest_t *test) {
    moved_bot_wait_and_move(test);
    moved_bot_no_call_leaves(test, 1);
    moved_bot_alert_says(test, MOVED_BOT_ALERT);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(", the message is still on the channel"));
    moved_bot_only_the_hand_closes(test);
    moved_bot_no_call_leaves(test, 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
}

static void t_moved_bot_withdraw_does_not_say_wait_when_the_chat_has_changed(ctest_t *test) {
    moved_bot_wait_and_move(test);
    moved_bot_withdraw_says(test, "This channel has another destination since the message went out");
    moved_bot_no_call_leaves(test, 1);
    moved_bot_alert_says(test, MOVED_BOT_ALERT);
    moved_bot_only_the_hand_closes(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
}

static void t_moved_bot_waiting_edit_never_leaves_for_the_new_chat(ctest_t *test) {
    moved_bot_send(test, MOVED_BOT_ONE, MOVED_BOT_ANSWER);
    moved_bot_change(test);
    approval_kit_set_place(test, MOVED_BOT_OTHER);
    moved_bot_no_call_leaves(test, 1);
    moved_bot_alert_says(test, MOVED_BOT_UNCHANGED);
}

static void t_moved_bot_named_chat_is_edited_and_deleted(ctest_t *test) {
    moved_bot_send(test, MOVED_BOT_ONE, MOVED_BOT_ANSWER);
    moved_bot_change(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    approval_kit_answer(test, MOVED_BOT_ANSWER);
    moved_bot_withdraw_says(test, "");
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "\"message_id\":42"));
    approval_kit_answer(test, MOVED_BOT_DELETED);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
}

static void t_moved_bot_send_answered_from_another_chat_is_unclear(ctest_t *test) {
    const char *const chats[] = {NULL, MOVED_BOT_ONE};
    for (uint32_t index = 0; index < 2u; index++) {
        moved_bot_send(test, chats[index], MOVED_BOT_OTHER_CHAT);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("-1005556667778"));
        CHECK(test, publications_unclear(publications_at(posting_bench_pubs(approval_kit_bench()), 0)));
        moved_bot_no_call_leaves(test, 1);
    }
}

static void t_moved_bot_edit_answered_for_another_message_keeps_the_number(ctest_t *test) {
    const publications_book *pubs;
    moved_bot_send(test, MOVED_BOT_ONE, MOVED_BOT_ANSWER);
    moved_bot_change(test);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, MOVED_BOT_OTHER_MESSAGE);
    pubs = posting_bench_pubs(approval_kit_bench());
    CHECK(test, publications_unclear(publications_at(pubs, 1)));
    CHECK(test, core_str_eq(publications_remote_id(pubs, publications_at(pubs, 0)), core_str_from_cstr("-1009998887776:42")));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says("alerts: 0 "));
    moved_bot_no_call_leaves(test, 2);
}

CTEST_SUITE("posting_moved_bot_system",
            {"live_post_is_not_deleted_in_the_new_chat", t_moved_bot_live_post_is_not_deleted_in_the_new_chat},
            {"live_post_is_not_changed_in_the_new_chat", t_moved_bot_live_post_is_not_changed_in_the_new_chat},
            {"waiting_deletion_never_leaves_for_the_new_chat", t_moved_bot_waiting_deletion_never_leaves_for_the_new_chat},
            {"withdraw_does_not_say_wait_when_the_chat_has_changed", t_moved_bot_withdraw_does_not_say_wait_when_the_chat_has_changed},
            {"waiting_edit_never_leaves_for_the_new_chat", t_moved_bot_waiting_edit_never_leaves_for_the_new_chat},
            {"named_chat_is_edited_and_deleted", t_moved_bot_named_chat_is_edited_and_deleted},
            {"send_answered_from_another_chat_is_unclear", t_moved_bot_send_answered_from_another_chat_is_unclear},
            {"edit_answered_for_another_message_keeps_the_number", t_moved_bot_edit_answered_for_another_message_keeps_the_number})
