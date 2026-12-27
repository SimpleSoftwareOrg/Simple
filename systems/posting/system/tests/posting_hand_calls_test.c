#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    CALLS_CAN_BOTH = 3,
    CALLS_TWO_STEPS = 8 | 32,
    CALLS_STEPS = 2,
    CALLS_PLACES = 5,
    CALLS_TURNS = 3,
    CALLS_LOOK_S = 900,
    CALLS_LOOKS = 40,
    CALLS_SOON = POSTING_BENCH_START_UTC + 50
};

typedef struct calls_place {
    const char *steps[CALLS_STEPS];
    const char *live;
    uint8_t step_count;
    uint8_t flags;
    uint8_t reserved[6];
} calls_place;

static const calls_place CALLS_TABLE[CALLS_PLACES] = {
    {.flags = CALLS_CAN_BOTH, .live = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}"},
    {.flags = 0},
    {.flags = CALLS_CAN_BOTH, .live = "{\"name\":\"accounts/100001/locations/200002/localPosts/p1\",\"state\":\"LIVE\","
                                      "\"searchUrl\":\"https://search.example/post/1\"}"},
    {.flags = CALLS_CAN_BOTH, .live = "{\"id\":\"101\",\"post_id\":\"100000000001_777\"}"},
    {.flags = CALLS_TWO_STEPS, .step_count = CALLS_STEPS,
     .steps = {"{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}", "{\"id\":\"ctr_1\"}"}}};

static uint32_t calls_after(ctest_t *test, uint8_t channel, uint8_t steps) {
    const calls_place *place = &CALLS_TABLE[channel - 1u];
    approval_kit_open(test, channel, place->flags);
    approval_kit_schedule(test, channel, CALLS_SOON);
    for (uint8_t step = 0; step < steps; step++) {
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
        approval_kit_answer(test, place->steps[step]);
    }
    CHECK_EQ_U64(test, approval_kit_calls(), steps);
    return steps;
}

static void calls_send(ctest_t *test, uint8_t channel) {
    const uint32_t before = calls_after(test, channel, CALLS_TABLE[channel - 1u].step_count);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), before + 1u);
}

static void calls_live(ctest_t *test, uint8_t channel) {
    calls_send(test, channel);
    approval_kit_answer(test, CALLS_TABLE[channel - 1u].live);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void calls_correct(ctest_t *test, uint8_t channel) {
    calls_live(test, channel);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\"") && approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void calls_delete(ctest_t *test, uint8_t channel) {
    calls_live(test, channel);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void calls_repeat(ctest_t *test, uint16_t operation) {
    const uint32_t before = approval_kit_calls();
    CHECK(test, approval_kit_repeat_call(operation));
    CHECK_EQ_U64(test, approval_kit_calls(), before + 1u);
    for (uint8_t mode = EDITORIAL_MODE_MANUAL; mode <= EDITORIAL_MODE_DESK; mode++) {
        approval_kit_mode(test, mode);
        CHECK(test, approval_kit_repeat_call(operation));
        CHECK_EQ_U64(test, approval_kit_calls(), before + 1u);
    }
}

static void t_hand_calls_the_channel_asks_right_before_a_send(ctest_t *test) {
    for (uint8_t channel = 1; channel <= CALLS_PLACES; channel++) {
        calls_send(test, channel);
        calls_repeat(test, CALLS_TABLE[channel - 1u].step_count == 0 ? CHANNELS_OP_SEND : CHANNELS_OP_PUBLISH_STEP);
    }
}

static void t_hand_calls_the_channel_asks_right_before_a_change(ctest_t *test) {
    for (uint8_t channel = 1; channel <= CALLS_PLACES; channel++) {
        if (CALLS_TABLE[channel - 1u].live == NULL) continue;
        calls_correct(test, channel);
        calls_repeat(test, CHANNELS_OP_EDIT);
        calls_delete(test, channel);
        calls_repeat(test, CHANNELS_OP_DELETE);
    }
}

static void t_hand_calls_nothing_is_queued_at_any_step(ctest_t *test) {
    for (uint8_t channel = 1; channel <= CALLS_PLACES; channel++) {
        for (uint8_t steps = 0; steps <= CALLS_TABLE[channel - 1u].step_count; steps++) {
            const uint32_t before = calls_after(test, channel, steps);
            approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
            for (uint8_t turn = 0; turn < CALLS_TURNS; turn++) approval_kit_run_to_call(test);
            CHECK_EQ_U64(test, approval_kit_calls(), before);
            CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("do=post it there by hand"));
        }
    }
}

static void t_hand_calls_an_answer_on_its_way_is_kept(ctest_t *test) {
    for (uint8_t channel = 1; channel <= CALLS_PLACES; channel++) {
        if (CALLS_TABLE[channel - 1u].live == NULL) continue;
        calls_send(test, channel);
        approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
        approval_kit_answer(test, CALLS_TABLE[channel - 1u].live);
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("state: live"));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1 "));
    }
}

static bool calls_told(ctest_t *test, const char *step) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(step);
}

static void calls_lost(ctest_t *test, bool is_lost_first, const char *step) {
    const uint32_t calls = approval_kit_calls();
    if (!is_lost_first) approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    if (is_lost_first) approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    for (uint32_t turn = 0; turn < CALLS_LOOKS && !calls_told(test, step); turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), CALLS_LOOK_S), EVSTEP_DONE);
    }
    CHECK(test, calls_told(test, step));
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void calls_lose_each(ctest_t *test, bool is_lost_first) {
    for (uint8_t channel = 1; channel <= CALLS_PLACES; channel++) {
        if (CALLS_TABLE[channel - 1u].live == NULL) continue;
        calls_send(test, channel);
        calls_lost(test, is_lost_first, " action=resolve pub_id=");
        calls_correct(test, channel);
        calls_lost(test, is_lost_first, " action=resolve pub_id=");
        calls_delete(test, channel);
        calls_lost(test, is_lost_first, "delete it by hand; then call resolve with outcome not_online");
    }
}

static void t_hand_calls_a_lost_answer_before_the_switch(ctest_t *test) { calls_lose_each(test, true); }

static void t_hand_calls_a_lost_answer_after_the_switch(ctest_t *test) { calls_lose_each(test, false); }

CTEST_SUITE("posting_hand_calls",
            {"the_channel_asks_right_before_a_send", t_hand_calls_the_channel_asks_right_before_a_send},
            {"the_channel_asks_right_before_a_change", t_hand_calls_the_channel_asks_right_before_a_change},
            {"nothing_is_queued_at_any_step", t_hand_calls_nothing_is_queued_at_any_step},
            {"an_answer_on_its_way_is_kept", t_hand_calls_an_answer_on_its_way_is_kept},
            {"a_lost_answer_before_the_switch", t_hand_calls_a_lost_answer_before_the_switch},
            {"a_lost_answer_after_the_switch", t_hand_calls_a_lost_answer_after_the_switch})
