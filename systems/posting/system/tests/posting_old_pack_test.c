#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"

enum { PACK_BOT = 1, PACK_CAN_BOTH = 3, PACK_ARGS = 200, PACK_AT = POSTING_BENCH_START_UTC + 900 };

static const char PACK_ASKS[] = "do=this text was withdrawn, do not post it now; was it posted already? call manual_posted if it was posted, else manual_skip";
static const char PACK_HOLDS[] = "nobody has said whether it was posted, so the new text is not sent";
static const char PACK_LINK[] = ",\"url\":\"https://example.test/42\"";

static bool pack_call(ctest_t *test, uint16_t action, const char *more) {
    static _Alignas(8) unsigned char room[sizeof(call_request) + PACK_ARGS];
    char args[PACK_ARGS] = "{\"pub_id\":\"";
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    call_request request = {.ticket = {.conn = 9100, .person = APPROVAL_KIT_PERSON, .tool = (uint16_t)(ASSIST_MANUAL_TOOL_FIRST + action),
                                       .caller = CALL_CALLER_PERSON},
                            .starts = 1, .address = {.system = 1, .slot = ASSIST_SCOPE}};
    CHECK(test, publications_key(approval_kit_post()->post_id, 1u, PACK_BOT, pub_id));
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(args + 11u + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    request.args_bytes = 43u + (uint32_t)snprintf(args + 43, sizeof args - 43u, "\"%s}", more);
    memcpy(room, &request, sizeof request);
    memcpy(room + sizeof request, args, request.args_bytes);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALL_REQUEST_7, room,
                                            (uint32_t)sizeof request + request.args_bytes), EVSTEP_DONE);
    return posting_bench_count_kind(approval_kit_bench(), ASSIST_CALL_REPLY) == 1u;
}

static uint32_t pack_open_count(void) {
    return manual_open_count(posting_bench_manual(approval_kit_bench()));
}

static void pack_ticks(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    for (uint32_t turn = 0; turn < 3u; turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
    }
}

static void pack_begin(ctest_t *test) {
    approval_kit_open(test, PACK_BOT, PACK_CAN_BOTH);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    approval_kit_schedule(test, PACK_BOT, PACK_AT);
    for (uint32_t turn = 0; turn < 4u; turn++) approval_kit_run_to_call(test);
    pack_ticks(test);
    CHECK_EQ_U64(test, pack_open_count(), 1);
}

static void pack_withdraw(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says("do not post it now") && approval_kit_says("call `waiting`"));
    pack_ticks(test);
}

static bool pack_plan_new_text(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, approval_kit_approve(test));
    return approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
}

static void t_old_pack_unopened_ends_with_the_withdrawal(ctest_t *test) {
    pack_begin(test);
    pack_withdraw(test);
    CHECK_EQ_U64(test, pack_open_count(), 0);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, !approval_kit_says("manual_posted") && !approval_kit_says("post it by hand"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says("manual_posted"));
    CHECK(test, pack_plan_new_text(test) && !approval_kit_says(PACK_HOLDS));
}

static void t_old_pack_opened_asks_first(ctest_t *test) {
    pack_begin(test);
    CHECK(test, pack_call(test, ASSIST_MANUAL_ACTION_PACK, ""));
    pack_withdraw(test);
    CHECK_EQ_U64(test, pack_open_count(), 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(PACK_ASKS) && !approval_kit_says("post it by hand"));
    CHECK(test, !pack_plan_new_text(test) && approval_kit_says(PACK_HOLDS) && approval_kit_says("manual_skip"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("action=manual_posted pub_id="));
}

static void t_old_pack_skipped_lets_the_new_text_go(ctest_t *test) {
    pack_begin(test);
    CHECK(test, pack_call(test, ASSIST_MANUAL_ACTION_PACK, ""));
    pack_withdraw(test);
    CHECK(test, !pack_plan_new_text(test));
    CHECK(test, pack_call(test, ASSIST_MANUAL_ACTION_SKIP, ",\"close_reason\":2"));
    CHECK_EQ_U64(test, pack_open_count(), 0);
    pack_ticks(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
}

static void t_old_pack_posted_is_online_and_withdrawn(ctest_t *test) {
    pack_begin(test);
    CHECK(test, pack_call(test, ASSIST_MANUAL_ACTION_PACK, ""));
    pack_withdraw(test);
    CHECK(test, pack_call(test, ASSIST_MANUAL_ACTION_POSTED, PACK_LINK));
    CHECK_EQ_U64(test, pack_open_count(), 0);
    pack_ticks(test);
    CHECK(test, !pack_plan_new_text(test) || approval_kit_says("online"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("resolve"));
}

CTEST_SUITE("posting_old_pack",
            {"unopened_ends_with_the_withdrawal", t_old_pack_unopened_ends_with_the_withdrawal},
            {"opened_asks_first", t_old_pack_opened_asks_first},
            {"skipped_lets_the_new_text_go", t_old_pack_skipped_lets_the_new_text_go},
            {"posted_is_online_and_withdrawn", t_old_pack_posted_is_online_and_withdrawn})
