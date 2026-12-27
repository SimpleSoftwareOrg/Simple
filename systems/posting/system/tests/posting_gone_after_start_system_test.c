#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { GONE_START_BOT = 1, GONE_START_FLAGS = 3, GONE_START_DAY_S = 86400, GONE_START_PAST_S = 88000 };

static void gone_start_settle(ctest_t *test) {
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
}

static void gone_start_resolve(ctest_t *test, const char *more) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char hex[33];
    char args[160];
    (void)publications_key(approval_kit_post()->post_id, 1u, GONE_START_BOT, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
}

static void gone_start_moved_and_gone(ctest_t *test) {
    static const e2e_answer_spec lost = {.status = 502u, .exchanged = 1u, .body = "{\"bad\":true}"};
    approval_kit_open(test, GONE_START_BOT, GONE_START_FLAGS);
    approval_kit_schedule(test, GONE_START_BOT, POSTING_BENCH_START_UTC + 60);
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    gone_start_settle(test);
    gone_start_resolve(test, ",\"outcome\":\"online\"");
    approval_kit_event(test, APPROVAL_KIT_START + GONE_START_DAY_S, 1);
    gone_start_settle(test);
    gone_start_resolve(test, ",\"outcome\":\"not_online\"");
}

static void gone_start_edit(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Another invented evening.\""));
}

static void gone_start_pass(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, GONE_START_PAST_S), EVSTEP_DONE);
}

static void gone_start_not_planned(ctest_t *test) {
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"due_utc\":1800100100"));
    CHECK(test, approval_kit_says("Not planned: the event has begun, so the post is not sent a second time."));
    gone_start_settle(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_gone_start_no_new_post_after_the_start(ctest_t *test) {
    gone_start_moved_and_gone(test);
    CHECK(test, approval_kit_approve(test));
    gone_start_pass(test);
    gone_start_not_planned(test);
}

static void t_gone_start_an_edit_does_not_send_it_either(ctest_t *test) {
    gone_start_moved_and_gone(test);
    gone_start_edit(test);
    CHECK(test, approval_kit_approve(test));
    gone_start_pass(test);
    gone_start_not_planned(test);
}

static void t_gone_start_a_later_start_lets_the_edited_post_go(ctest_t *test) {
    gone_start_moved_and_gone(test);
    gone_start_edit(test);
    gone_start_pass(test);
    approval_kit_event(test, APPROVAL_KIT_START + 3 * GONE_START_DAY_S, 1);
    gone_start_edit(test);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"due_utc\":1800100100"));
}

CTEST_SUITE("posting_gone_after_start_system",
            {"no_new_post_after_the_start", t_gone_start_no_new_post_after_the_start},
            {"an_edit_does_not_send_it_either", t_gone_start_an_edit_does_not_send_it_either},
            {"a_later_start_lets_the_edited_post_go", t_gone_start_a_later_start_lets_the_edited_post_go})
