#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { FIND_BOT = 1, FIND_DAY_S = 86400, FIND_CLOSED_AT_ONCE = 16,
       FIND_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

static const char FIND_ONLINE[] = ",\"outcome\":\"online\",\"message\":\"42\"";
static const char FIND_AS_SENT[] = "Friday, 15 January 2027 at 12:00";
static const char FIND_NOW[] = "Saturday, 16 January 2027 at 12:00";

static void find_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 2; round++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 10), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    }
}

static bool find_resolve(ctest_t *test, uint32_t revision, const char *more) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char args[200];
    char hex[2 * EDITORIAL_ID_BYTES + 1];
    (void)publications_key(approval_kit_post()->post_id, revision, FIND_BOT, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void find_unclear(ctest_t *test) {
    static const e2e_answer_spec lost = {.status = 502u, .outcome = 0u, .exchanged = 1u, .body = "{\"bad\":true}"};
    approval_kit_open(test, FIND_BOT, FIND_CAN_BOTH);
    approval_kit_schedule(test, FIND_BOT, POSTING_BENCH_START_UTC + 60);
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
}

static void find_move(ctest_t *test, uint32_t days) {
    approval_kit_event(test, APPROVAL_KIT_START + (int64_t)days * FIND_DAY_S, 1);
    find_wait(test);
}

static bool find_names(const char *start, const char *other) {
    return approval_kit_says(start) && !approval_kit_says(other);
}

static bool find_alert(ctest_t *test) {
    return approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}");
}

static void t_find_a_post_is_looked_for_by_the_start_it_was_sent_with(ctest_t *test) {
    find_unclear(test);
    CHECK(test, find_resolve(test, 1u, "") && find_names(FIND_AS_SENT, FIND_NOW));
    find_move(test, 1u);
    CHECK(test, find_resolve(test, 1u, "") && find_names(FIND_AS_SENT, FIND_NOW));
    CHECK(test, approval_kit_says("the post still names "));
    approval_kit_restart(test);
    CHECK(test, find_resolve(test, 1u, "") && find_names(FIND_AS_SENT, FIND_NOW));
}

static void t_find_a_post_is_corrected_to_the_start_of_today(ctest_t *test) {
    find_unclear(test);
    CHECK(test, find_resolve(test, 1u, FIND_ONLINE));
    find_move(test, 1u);
    CHECK(test, approval_kit_approve(test));
    find_wait(test);
    CHECK(test, find_resolve(test, 2u, "") && find_names(FIND_NOW, FIND_AS_SENT));
    CHECK(test, find_alert(test) && find_names(FIND_NOW, FIND_AS_SENT));
}

static void find_take_down(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    find_wait(test);
    CHECK(test, find_alert(test) && approval_kit_says("alerts: 1 ") && approval_kit_deleted_by_hand(test));
    CHECK(test, find_alert(test) && approval_kit_says("alerts: 0 "));
}

static void find_close_all(ctest_t *test, uint32_t revisions) {
    find_unclear(test);
    CHECK(test, find_resolve(test, 1u, FIND_ONLINE));
    for (uint32_t revision = 2; revision <= revisions; revision++) {
        find_move(test, revision - 1u);
        CHECK(test, approval_kit_approve(test));
        find_wait(test);
        CHECK(test, find_resolve(test, revision, ",\"outcome\":\"online\""));
    }
    CHECK_EQ_U64(test, approval_kit_post()->revision, revisions);
    find_take_down(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"A new post\""));
}

static void t_find_a_message_with_many_revisions_is_closed(ctest_t *test) {
    static const uint32_t revisions[] = {2u, 16u, 17u, 33u};
    for (uint32_t row = 0; row < sizeof revisions / sizeof revisions[0]; row++) find_close_all(test, revisions[row]);
}

CTEST_SUITE("posting_find_words",
            {"a_post_is_looked_for_by_the_start_it_was_sent_with", t_find_a_post_is_looked_for_by_the_start_it_was_sent_with},
            {"a_post_is_corrected_to_the_start_of_today", t_find_a_post_is_corrected_to_the_start_of_today},
            {"a_message_with_many_revisions_is_closed", t_find_a_message_with_many_revisions_is_closed})
