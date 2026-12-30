#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    OPEN_BOT = 1,
    OPEN_GOOGLE = 3,
    OPEN_CAN_BOTH = 3,
    OPEN_SOON = POSTING_BENCH_START_UTC + 50,
    OPEN_SHORT_TICKS = 8,
    OPEN_TICKS = 40,
    OPEN_SHORT_S = 5,
    OPEN_LONG_S = 900
};

static const char OPEN_NOTHING_YET[] = " do=nothing yet: wait a minute, then call alerts again; it then names resolve to settle this ";

typedef struct open_case {
    const char *reason;
    uint32_t revision;
    uint8_t channel;
    uint8_t reserved[3];
} open_case;

static const char OPEN_POST[] = "reason=the channel gave no clear answer; the post may be online first_utc=";
static const char OPEN_TEXT[] = "reason=the channel's answer was lost; the old text is online, the new one may be first_utc=";
static const open_case OPEN_SEND = {.reason = OPEN_POST, .revision = 1u, .channel = OPEN_BOT};
static const open_case OPEN_LOOKED = {.reason = OPEN_POST, .revision = 1u, .channel = OPEN_GOOGLE};
static const open_case OPEN_CHANGE = {.reason = OPEN_TEXT, .revision = 2u, .channel = OPEN_BOT};
static uint32_t open_told;

static bool open_resolve(ctest_t *test, const open_case *item) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char args[160];
    char hex[33];
    CHECK(test, publications_key(approval_kit_post()->post_id, item->revision, item->channel, pub_id));
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"not_online\"}", hex);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void open_says_wait(ctest_t *test, const open_case *item) {
    CHECK(test, approval_kit_says(item->reason) && approval_kit_says(" action=show post_id="));
    CHECK(test, approval_kit_says(OPEN_NOTHING_YET));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    open_told += 1u;
}

static bool open_asks_to_settle(ctest_t *test, const open_case *item) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, !approval_kit_says("deletion") && !approval_kit_says("withdraw"));
    if (approval_kit_says("alerts: 0 ")) return false;
    CHECK(test, approval_kit_says("alerts: 1 "));
    if (approval_kit_says(" action=resolve pub_id=")) return true;
    open_says_wait(test, item);
    return false;
}

static void open_wait(ctest_t *test, uint32_t turn) {
    const e2e_answer_spec busy = {.status = 503, .exchanged = 1u, .body = "{}"};
    const uint32_t calls = approval_kit_calls();
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), turn < OPEN_SHORT_TICKS ? OPEN_SHORT_S : OPEN_LONG_S), EVSTEP_DONE);
    if (approval_kit_calls() == calls) return;
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &busy), EVSTEP_DONE);
}

static uint32_t open_settles(ctest_t *test, const open_case *item) {
    uint32_t turn = 0;
    open_told = 0;
    approval_kit_restart(test);
    while (turn < OPEN_TICKS && !open_asks_to_settle(test, item)) {
        CHECK(test, !open_resolve(test, item));
        CHECK(test, approval_kit_says("it is not known yet how this publication ends") || approval_kit_says("Simple is still looking whether"));
        open_wait(test, turn);
        turn += 1u;
    }
    CHECK(test, open_told > 0u && turn < OPEN_TICKS);
    CHECK(test, open_resolve(test, item) && approval_kit_says("Closed: "));
    return turn;
}

static void open_sent(ctest_t *test, uint8_t channel) {
    approval_kit_open(test, channel, OPEN_CAN_BOTH);
    approval_kit_schedule(test, channel, OPEN_SOON);
    approval_kit_run_to_call(test);
}

static void t_open_answer_to_a_send_without_a_look(ctest_t *test) {
    open_sent(test, OPEN_BOT);
    CHECK(test, open_settles(test, &OPEN_SEND) < OPEN_SHORT_TICKS);
}

static void t_open_answer_to_a_send_before_and_after_the_looks(ctest_t *test) {
    open_sent(test, OPEN_GOOGLE);
    CHECK(test, open_settles(test, &OPEN_LOOKED) > OPEN_SHORT_TICKS);
}

static void t_open_answer_to_a_correction(ctest_t *test) {
    open_sent(test, OPEN_BOT);
    approval_kit_answer(test, "{\"ok\":true,\"result\":{\"message_id\":42}}");
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\"") && approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, open_settles(test, &OPEN_CHANGE) < OPEN_SHORT_TICKS);
}

CTEST_SUITE("posting_open_answer",
            {"to_a_send_without_a_look", t_open_answer_to_a_send_without_a_look},
            {"to_a_send_before_and_after_the_looks", t_open_answer_to_a_send_before_and_after_the_looks},
            {"to_a_correction", t_open_answer_to_a_correction})
