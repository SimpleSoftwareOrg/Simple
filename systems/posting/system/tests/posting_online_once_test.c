#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { ONCE_BOT = 1, ONCE_CAN_BOTH = 3, ONCE_LIMIT_S = 120, ONCE_TURNS = 5 };

static const char ONCE_POST[] = "10000000000000000000000000000029";
static const char ONCE_ONLINE[] = "Not planned: this post is online with this text since Friday, 15 January 2027 at ";
static const char ONCE_STEPS[] = ", and a second one is not sent. To correct it call edit; to take it down call withdraw; for another post call compose.";

static void once_pub_id(ctest_t *test, uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    memset(pub_id, 0, EDITORIAL_ID_BYTES);
    CHECK(test, publications_key(approval_kit_post()->post_id, approval_kit_post()->revision, ONCE_BOT, pub_id));
}

static uint8_t once_state(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *record;
    once_pub_id(test, pub_id);
    record = publications_by_id(posting_bench_pubs(approval_kit_bench()), pub_id);
    return record == NULL ? 0u : record->state;
}

static bool once_resolve(ctest_t *test, const char *outcome) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    char hex[2u * EDITORIAL_ID_BYTES + 1u];
    char args[96];
    once_pub_id(test, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"}", hex, outcome);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static bool once_plan(ctest_t *test) {
    return approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
}

static void once_pass(ctest_t *test, uint32_t calls) {
    for (uint32_t turn = 0; turn < ONCE_TURNS; turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 2u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
        e2e_drain_editorial(approval_kit_bench(), 1u);
    }
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void once_miss_it(ctest_t *test) {
    const editorial_missed_limit_set limit = {.limit_s = ONCE_LIMIT_S};
    approval_kit_open(test, ONCE_BOT, ONCE_CAN_BOTH);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit), EVSTEP_DONE);
    approval_kit_schedule(test, ONCE_BOT, POSTING_BENCH_START_UTC + 90);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), ONCE_BOT, 0u), EVSTEP_DONE);
    simclock_advance(&approval_kit_bench()->clock, (ONCE_LIMIT_S + 200u) * 1000u);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), ONCE_BOT, 1u), EVSTEP_DONE);
    once_pass(test, 0u);
    CHECK_EQ_U64(test, once_state(test), EDITORIAL_PUB_FAILED_STATE);
}

static void once_by_hand(ctest_t *test) {
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK(test, once_resolve(test, "online"));
    CHECK_EQ_U64(test, once_state(test), EDITORIAL_PUB_LIVE_STATE);
    approval_kit_mode(test, EDITORIAL_MODE_API);
}

static void once_nothing_is_open(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says(ONCE_POST) && !approval_kit_says("posts_not_sent"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says(ONCE_POST));
}

static void t_online_once_a_post_put_there_by_hand_is_not_planned_again(ctest_t *test) {
    for (uint32_t round = 0; round < 2u; round++) {
        once_miss_it(test);
        once_by_hand(test);
        if (round != 0) approval_kit_restart(test);
        CHECK(test, !once_plan(test) && approval_kit_says(ONCE_ONLINE) && approval_kit_says(ONCE_STEPS));
        once_pass(test, 0u);
        once_nothing_is_open(test);
    }
}

static void t_online_once_it_is_not_given_to_a_person_again_either(ctest_t *test) {
    once_miss_it(test);
    once_by_hand(test);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK(test, !once_plan(test) && approval_kit_says(ONCE_ONLINE));
    once_pass(test, 0u);
    CHECK_EQ_U64(test, once_state(test), EDITORIAL_PUB_LIVE_STATE);
    once_nothing_is_open(test);
}

static void t_online_once_a_time_it_had_already_got_is_over(ctest_t *test) {
    for (uint32_t round = 0; round < 2u; round++) {
        const uint32_t missed = round;
        uint32_t before;
        once_miss_it(test);
        CHECK(test, once_plan(test));
        if (round != 0) approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
        simclock_advance(&approval_kit_bench()->clock, 20000u * missed);
        if (round != 0) approval_kit_mode(test, EDITORIAL_MODE_API);
        before = approval_kit_count(EDITORIAL_POST_MISSED);
        once_by_hand(test);
        once_pass(test, 0u);
        CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_MISSED), before);
        once_nothing_is_open(test);
    }
}

static void t_online_once_send_again_is_refused(ctest_t *test) {
    once_miss_it(test);
    once_by_hand(test);
    CHECK(test, !once_resolve(test, "send_again"));
    once_pass(test, 0u);
}

static void t_online_once_a_new_text_does_not_go_out_beside_it(ctest_t *test) {
    once_miss_it(test);
    once_by_hand(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Changed\""));
    (void)approval_kit_approve(test);
    CHECK(test, !once_plan(test));
    once_pass(test, 0u);
}

static void t_online_once_a_post_taken_down_goes_out_again_as_a_new_text(ctest_t *test) {
    once_miss_it(test);
    once_by_hand(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, !once_plan(test) && approval_kit_says("this post was withdrawn"));
    CHECK(test, approval_kit_deleted_by_hand(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Once more\"") && approval_kit_approve(test));
    CHECK(test, once_plan(test));
    once_pass(test, 1u);
}

CTEST_SUITE("posting_online_once",
            {"a_post_put_there_by_hand_is_not_planned_again", t_online_once_a_post_put_there_by_hand_is_not_planned_again},
            {"it_is_not_given_to_a_person_again_either", t_online_once_it_is_not_given_to_a_person_again_either},
            {"a_time_it_had_already_got_is_over", t_online_once_a_time_it_had_already_got_is_over},
            {"send_again_is_refused", t_online_once_send_again_is_refused},
            {"a_new_text_does_not_go_out_beside_it", t_online_once_a_new_text_does_not_go_out_beside_it},
            {"a_post_taken_down_goes_out_again_as_a_new_text", t_online_once_a_post_taken_down_goes_out_again_as_a_new_text})
