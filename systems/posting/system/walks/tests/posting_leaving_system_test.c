#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum { LEAVING_BOT = 1, LEAVING_SOON = POSTING_BENCH_START_UTC + 50, LEAVING_OTHER = 77, LEAVING_ROUNDS = 3 };

static const char LEAVING_LIVE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char LEAVING_NOT_FOUND[] =
    "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message to delete not found\"}";
static const char LEAVING_NO_RIGHT[] = "{\"ok\":false,\"error_code\":403,\"description\":\"Forbidden: not enough rights\"}";
static const char LEAVING_CALL[] = " and outcome \"not_online\". Until then the message counts as online.";

static void leaving_answer(ctest_t *test, uint16_t status, const char *body) {
    const e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), LEAVING_ROUNDS);
}

static void leaving_withdraw(ctest_t *test, uint16_t status, const char *body) {
    approval_kit_open(test, LEAVING_BOT, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    approval_kit_schedule(test, LEAVING_BOT, LEAVING_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, LEAVING_LIVE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says("Withdrawn post ") && !approval_kit_says("by hand") && !approval_kit_says("deleted nothing"));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    leaving_answer(test, status, body);
}

static bool leaving_alerts_say(ctest_t *test, const char *count, const char *more) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(count) && approval_kit_says(more);
}

static void leaving_sends(ctest_t *test, uint32_t calls) {
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Second text"));
}

static void leaving_plans(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\"") && approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
}

static void leaving_goes_out(ctest_t *test, uint32_t calls) {
    leaving_plans(test);
    approval_kit_restart(test);
    leaving_sends(test, calls);
}

static void leaving_withdraw_again(ctest_t *test) {
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says("the old message may still be online") && approval_kit_says("delete it by hand"));
    CHECK(test, approval_kit_says("call resolve with pub_id=") && approval_kit_says(LEAVING_CALL));
    CHECK(test, leaving_alerts_say(test, "alerts: 1 ", " action=resolve pub_id="));
}

static void t_a_repeated_withdraw_is_refused_and_leaves_one_alert(ctest_t *test) {
    leaving_withdraw(test, 502u, "{\"bad\":true}");
    for (uint32_t round = 0; round < LEAVING_ROUNDS; round++) leaving_withdraw_again(test);
    approval_kit_restart(test);
    CHECK(test, leaving_alerts_say(test, "alerts: 1 ", " action=resolve pub_id="));
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, approval_kit_deleted_by_hand(test));
    CHECK(test, leaving_alerts_say(test, "alerts: 0 ", ""));
}

static void t_waiting_and_show_say_why_the_new_text_does_not_go_out(ctest_t *test) {
    leaving_withdraw(test, 403u, LEAVING_NO_RIGHT);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\"") && approval_kit_approve(test));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(" action=resolve pub_id="));
    CHECK(test, approval_kit_says("the old message"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" action=resolve pub_id="));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static bool leaving_both_lists_say(ctest_t *test, const char *step) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(step));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return !approval_kit_says(" action=withdraw ");
}

static void t_a_running_deletion_lets_the_new_text_wait(ctest_t *test) {
    approval_kit_open(test, LEAVING_BOT, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    approval_kit_schedule(test, LEAVING_BOT, LEAVING_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, LEAVING_LIVE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, leaving_both_lists_say(test, " action=approve "));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, leaving_both_lists_say(test, " action=show "));
    approval_kit_run_to_call(test);
    CHECK(test, leaving_both_lists_say(test, " action=show "));
    leaving_answer(test, 200u, "{\"ok\":true,\"result\":true}");
    CHECK(test, leaving_both_lists_say(test, " action=schedule "));
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_the_channel_proves_that_the_message_is_gone(ctest_t *test) {
    leaving_withdraw(test, 400u, LEAVING_NOT_FOUND);
    CHECK(test, leaving_alerts_say(test, "alerts: 0 ", ""));
    leaving_withdraw(test, 403u, LEAVING_NO_RIGHT);
    CHECK(test, leaving_alerts_say(test, "alerts: 1 ", " action=resolve pub_id="));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    leaving_answer(test, 400u, LEAVING_NOT_FOUND);
    CHECK(test, leaving_alerts_say(test, "alerts: 0 ", ""));
    leaving_goes_out(test, 4);
}

static void t_another_post_on_the_channel_goes_out(ctest_t *test) {
    static const char OTHER[] = "{\"post_id\":\"1000000000000000000000000000004d\"";
    static const char label[] = "content_hash: ";
    char args[160];
    const char *found;
    leaving_withdraw(test, 502u, "{\"bad\":true}");
    walk_draft_without_event(test, LEAVING_BOT, LEAVING_OTHER, "Another post");
    (void)snprintf(args, sizeof args, "%s}", OTHER);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SHOW, args));
    found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(args, sizeof args, "%s,\"content_hash\":\"%.64s\"}", OTHER, found + strlen(label));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_APPROVE, args));
    (void)snprintf(args, sizeof args, "%s,\"at\":\"now\"}", OTHER);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SCHEDULE, args));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Another post"));
}

static bool leaving_resolve(ctest_t *test, const char *outcome) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    char hex[WALK_HEX];
    char args[128];
    (void)publications_key(approval_kit_post()->post_id, 1u, LEAVING_BOT, pub_id);
    walk_hex(pub_id, hex);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"}", hex, outcome);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void t_a_false_word_that_it_is_online_sends_nothing(ctest_t *test) {
    leaving_withdraw(test, 502u, "{\"bad\":true}");
    CHECK(test, !leaving_resolve(test, "online") && approval_kit_says("Nothing changed."));
    CHECK(test, leaving_alerts_say(test, "alerts: 1 ", " action=resolve pub_id="));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_a_false_word_that_it_is_gone_sends_nothing_by_itself(ctest_t *test) {
    leaving_withdraw(test, 403u, LEAVING_NO_RIGHT);
    CHECK(test, leaving_resolve(test, "not_online"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\"") && approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, !leaving_resolve(test, "online"));
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "Second text"));
    CHECK(test, leaving_alerts_say(test, "alerts: 0 ", ""));
}

static void leaving_folds_closed(const editorial_pub_follow_closed *closed) {
    unsigned char room[sizeof *closed];
    posting_bench *bench = approval_kit_bench();
    ev_head head = bench->records[bench->record_count - 1u].head;
    head.kind = EDITORIAL_PUB_FOLLOW_CLOSED;
    head.len = (uint32_t)sizeof *closed;
    memcpy(room, closed, sizeof room);
    evstep_fold(&bench->plan, 0, &head, room);
}

static void t_an_older_log_that_closed_it_by_withdraw_reads_the_same(ctest_t *test) {
    editorial_pub_follow_closed closed = {.channel = LEAVING_BOT, .reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN};
    leaving_withdraw(test, 502u, "{\"bad\":true}");
    (void)publications_key(approval_kit_post()->post_id, 1u, LEAVING_BOT, closed.pub_id);
    memcpy(closed.post_id, approval_kit_post()->post_id, sizeof closed.post_id);
    leaving_folds_closed(&closed);
    CHECK(test, leaving_alerts_say(test, "alerts: 0 ", ""));
    leaving_plans(test);
    leaving_sends(test, 3);
}

CTEST_SUITE("posting_leaving_system",
            {"a_repeated_withdraw_is_refused_and_leaves_one_alert", t_a_repeated_withdraw_is_refused_and_leaves_one_alert},
            {"waiting_and_show_say_why_the_new_text_does_not_go_out", t_waiting_and_show_say_why_the_new_text_does_not_go_out},
            {"a_running_deletion_lets_the_new_text_wait", t_a_running_deletion_lets_the_new_text_wait},
            {"the_channel_proves_that_the_message_is_gone", t_the_channel_proves_that_the_message_is_gone},
            {"another_post_on_the_channel_goes_out", t_another_post_on_the_channel_goes_out},
            {"a_false_word_that_it_is_online_sends_nothing", t_a_false_word_that_it_is_online_sends_nothing},
            {"a_false_word_that_it_is_gone_sends_nothing_by_itself", t_a_false_word_that_it_is_gone_sends_nothing_by_itself},
            {"an_older_log_that_closed_it_by_withdraw_reads_the_same", t_an_older_log_that_closed_it_by_withdraw_reads_the_same})
