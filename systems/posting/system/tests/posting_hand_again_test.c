#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    AGAIN_BOT = 1,
    AGAIN_CAN_BOTH = 3,
    AGAIN_OTHER = 42,
    AGAIN_TURNS = 6,
    AGAIN_ARGS = 200,
    AGAIN_NOW = POSTING_BENCH_START_UTC + 50,
    AGAIN_LATER = POSTING_BENCH_START_UTC + 900
};

static const char AGAIN_SENT[] = "{\"ok\":true,\"result\":{\"message_id\":42}}";
static const char AGAIN_POSTED[] = ",\"url\":\"https://t.me/example/7\",\"checklist_checked\":true";

static void again_runs(ctest_t *test, uint32_t calls) {
    for (uint32_t turn = 0; turn < AGAIN_TURNS; turn++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void again_desc(ctest_t *test, uint8_t mode) {
    const e2e_chan_spec spec = {.channel = AGAIN_BOT, .mode = mode, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY,
                                .service = mode == EDITORIAL_MODE_API ? 1 : 0, .flags = AGAIN_CAN_BOTH, .image_max = 4, .name = "chan"};
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &spec), EVSTEP_DONE);
}

static void again_by_hand(ctest_t *test) {
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    again_desc(test, EDITORIAL_MODE_MANUAL);
}

static void again_back(ctest_t *test, bool is_setting_first, uint32_t calls) {
    if (is_setting_first) approval_kit_mode(test, EDITORIAL_MODE_API);
    else again_desc(test, EDITORIAL_MODE_API);
    again_runs(test, calls);
    approval_kit_restart(test);
    if (is_setting_first) again_desc(test, EDITORIAL_MODE_API);
    else approval_kit_mode(test, EDITORIAL_MODE_API);
    again_runs(test, calls);
    approval_kit_restart(test);
    again_runs(test, calls);
}

static void again_manual(ctest_t *test, uint16_t action, const char *more) {
    static _Alignas(8) unsigned char room[sizeof(call_request) + AGAIN_ARGS];
    char args[AGAIN_ARGS];
    char hex[33];
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    const uint32_t before = posting_bench_count_kind(approval_kit_bench(), ASSIST_CALL_REPLY);
    call_request request = {.ticket = {.conn = 9100, .person = APPROVAL_KIT_PERSON, .tool = ASSIST_MANUAL_TOOL_FIRST + action,
                                       .caller = CALL_CALLER_PERSON}, .starts = 1, .address = {.system = 1, .slot = ASSIST_SCOPE}};
    CHECK(test, publications_key(approval_kit_post()->post_id, 1u, AGAIN_BOT, pub_id));
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    request.args_bytes = (uint32_t)strlen(args);
    memcpy(room, &request, sizeof request);
    memcpy(room + sizeof request, args, request.args_bytes);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALL_REQUEST_7, room,
                                            (uint32_t)sizeof request + request.args_bytes), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(approval_kit_bench(), ASSIST_CALL_REPLY), before + 1u);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void again_pack(ctest_t *test) {
    approval_kit_open(test, AGAIN_BOT, AGAIN_CAN_BOTH);
    approval_kit_schedule(test, AGAIN_BOT, AGAIN_LATER);
    again_by_hand(test);
    again_runs(test, 0);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    again_manual(test, ASSIST_MANUAL_ACTION_PACK, "");
}

static bool again_is_live(ctest_t *test) {
    return approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("state: live");
}

static bool again_alerts_say(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(words);
}

static void t_hand_again_posted_by_hand_stays_the_only_one(ctest_t *test) {
    for (uint32_t order = 0; order < 2u; order++) {
        again_pack(test);
        again_manual(test, ASSIST_MANUAL_ACTION_POSTED, AGAIN_POSTED);
        CHECK(test, again_is_live(test));
        again_back(test, order == 0, 0);
        CHECK(test, again_is_live(test));
        (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
        again_runs(test, 0);
    }
}

static void t_hand_again_a_new_text_for_a_post_posted_by_hand(ctest_t *test) {
    again_pack(test);
    again_manual(test, ASSIST_MANUAL_ACTION_POSTED, AGAIN_POSTED);
    again_back(test, true, 0);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\""));
    (void)approval_kit_approve(test);
    again_runs(test, 0);
    (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    again_runs(test, 0);
    CHECK(test, again_alerts_say(test, "by hand") && approval_kit_says("Winter Show"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says("action=schedule"));
}

static void t_hand_again_a_withdrawal_asks_a_person(ctest_t *test) {
    again_pack(test);
    again_manual(test, ASSIST_MANUAL_ACTION_POSTED, AGAIN_POSTED);
    again_back(test, false, 0);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    again_runs(test, 0);
    CHECK(test, again_alerts_say(test, "delete it there by hand") || approval_kit_says("remove it by hand"));
}

static void t_hand_again_a_skipped_or_opened_pack_sends_nothing(ctest_t *test) {
    for (uint32_t order = 0; order < 4u; order++) {
        again_pack(test);
        if (order >= 2u) again_manual(test, ASSIST_MANUAL_ACTION_SKIP, ",\"close_reason\":1");
        again_back(test, order % 2u == 0, 0);
    }
}

static void t_hand_again_a_lost_answer_waits_for_resolve(ctest_t *test) {
    const e2e_answer_spec lost = {.status = 502, .exchanged = 1, .body = "{\"bad\":true}"};
    approval_kit_open(test, AGAIN_BOT, AGAIN_CAN_BOTH);
    approval_kit_schedule(test, AGAIN_BOT, AGAIN_NOW);
    approval_kit_run_to_call(test);
    again_by_hand(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    again_runs(test, 1);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK(test, again_alerts_say(test, "action=resolve pub_id=") && !approval_kit_says("manual_pack") && !approval_kit_says("post it there by hand"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says("manual_posted"));
    again_back(test, true, 1);
    CHECK(test, again_alerts_say(test, "action=resolve pub_id="));
}

static void t_hand_again_a_put_off_call_does_not_leave_later(ctest_t *test) {
    const e2e_answer_spec busy = {.status = 429, .exchanged = 1,
                                  .body = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":900}}"};
    for (uint32_t order = 0; order < 2u; order++) {
        approval_kit_open(test, AGAIN_BOT, AGAIN_CAN_BOTH);
        approval_kit_schedule(test, AGAIN_BOT, AGAIN_NOW);
        approval_kit_run_to_call(test);
        CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &busy), EVSTEP_DONE);
        again_by_hand(test);
        if (order == 1u) again_runs(test, 1);
        again_back(test, order == 0, 1);
    }
}

static bool again_other(ctest_t *test, uint16_t tool, const char *more) {
    char args[AGAIN_ARGS];
    (void)snprintf(args, sizeof args, "{\"post_id\":\"1000000000000000000000000000002a\"%s}", more);
    return approval_kit_tool(test, tool, args);
}

static void t_hand_again_only_the_post_that_was_not_posted_goes_out(ctest_t *test) {
    const e2e_post_spec other = {.num = AGAIN_OTHER, .channel = AGAIN_BOT, .mode = 1, .text = "The other dances", .due_utc = AGAIN_LATER};
    approval_kit_open(test, AGAIN_BOT, AGAIN_CAN_BOTH);
    approval_kit_schedule(test, AGAIN_BOT, AGAIN_LATER);
    CHECK_EQ_I64(test, e2e_schedule_to_due(approval_kit_bench(), &other), EVSTEP_DONE);
    again_by_hand(test);
    again_runs(test, 0);
    again_manual(test, ASSIST_MANUAL_ACTION_POSTED, AGAIN_POSTED);
    CHECK(test, again_is_live(test));
    again_back(test, true, 0);
    CHECK(test, again_other(test, POSTING_TOOL_EDIT, ",\"text\":\"The other sings\""));
    CHECK(test, again_other(test, POSTING_TOOL_APPROVE, "") && again_other(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    again_runs(test, 1);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "The other sings"));
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "Come and"));
    approval_kit_answer(test, AGAIN_SENT);
    again_runs(test, 1);
}

CTEST_SUITE("posting_hand_again",
            {"posted_by_hand_stays_the_only_one", t_hand_again_posted_by_hand_stays_the_only_one},
            {"a_new_text_for_a_post_posted_by_hand", t_hand_again_a_new_text_for_a_post_posted_by_hand},
            {"a_withdrawal_asks_a_person", t_hand_again_a_withdrawal_asks_a_person},
            {"a_skipped_or_opened_pack_sends_nothing", t_hand_again_a_skipped_or_opened_pack_sends_nothing},
            {"a_lost_answer_waits_for_resolve", t_hand_again_a_lost_answer_waits_for_resolve},
            {"a_put_off_call_does_not_leave_later", t_hand_again_a_put_off_call_does_not_leave_later},
            {"only_the_post_that_was_not_posted_goes_out", t_hand_again_only_the_post_that_was_not_posted_goes_out})
