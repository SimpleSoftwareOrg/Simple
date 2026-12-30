#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { LAST_BOT = 1, LAST_CAN_BOTH = 3, LAST_TURNS = 10 };

static const char LAST_SENT[] = "{\"ok\":true,\"result\":{\"message_id\":42}}";
static const char LAST_DONE[] = "{\"ok\":true,\"result\":true}";

static bool last_is_queued(void) {
    return chan_sync_in_flight(posting_bench_sync(approval_kit_bench()), LAST_BOT) != NULL;
}

static void last_live(ctest_t *test) {
    approval_kit_open(test, LAST_BOT, LAST_CAN_BOTH);
    approval_kit_schedule(test, LAST_BOT, POSTING_BENCH_START_UTC + 90);
    for (uint32_t turn = 0; turn < 2u; turn++) (void)e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    approval_kit_answer(test, LAST_SENT);
}

static void last_held_all_ways(ctest_t *test) {
    const editorial_missed_limit_set limit = {.limit_s = 60};
    const editorial_rule_quiet_date date = {.local_day = rules_local_day(&posting_bench_rules(approval_kit_bench())->zone, POSTING_BENCH_START_UTC)};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_QUIET_DATE_SET, &date, sizeof date), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), LAST_BOT, 0u), EVSTEP_DONE);
    simclock_advance(&approval_kit_bench()->clock, 600000u);
}

static void last_change_goes(ctest_t *test, const char *answer, bool is_restarted) {
    e2e_drain_editorial(approval_kit_bench(), 3u);
    for (uint32_t turn = 0; turn < LAST_TURNS && !last_is_queued(); turn++) (void)e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u);
    CHECK(test, last_is_queued() && approval_kit_calls() == 1u);
    last_held_all_ways(test);
    if (is_restarted) approval_kit_restart(test);
    (void)e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u);
    CHECK_EQ_U64(test, approval_kit_calls(), 2u);
    approval_kit_answer(test, answer);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0"));
}

static void t_last_look_a_deletion_still_goes(ctest_t *test) {
    for (uint32_t round = 0; round < 2u; round++) {
        last_live(test);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        last_change_goes(test, LAST_DONE, round != 0);
    }
}

static void t_last_look_a_correction_still_goes(ctest_t *test) {
    for (uint32_t round = 0; round < 2u; round++) {
        last_live(test);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Changed\"") && approval_kit_approve(test));
        last_change_goes(test, LAST_SENT, round != 0);
    }
}

CTEST_SUITE("posting_last_look_system",
            {"a_deletion_still_goes", t_last_look_a_deletion_still_goes},
            {"a_correction_still_goes", t_last_look_a_correction_still_goes})
