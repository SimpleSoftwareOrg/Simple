#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { WATCH_SYS_CHANNEL = 3, WATCH_SYS_NO_TOKEN = 6, WATCH_SYS_CAN_ALL = 3, WATCH_SYS_LATER_S = 700 };

static const char watch_sys_live[] =
    "{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"LIVE\"}";
static const char watch_sys_new_text[] = ",\"text\":\"Come and dance all night\"";

static void watch_sys_answer(ctest_t *test, uint16_t status, uint8_t outcome, const char *body) {
    e2e_answer_spec answer = {.status = status, .outcome = outcome, .exchanged = status != 0 ? 1u : 0u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void watch_sys_tick(ctest_t *test, uint32_t advance_s) {
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), advance_s), EVSTEP_DONE);
}

static void watch_sys_sent(ctest_t *test) {
    approval_kit_open(test, WATCH_SYS_CHANNEL, WATCH_SYS_CAN_ALL);
    approval_kit_schedule(test, WATCH_SYS_CHANNEL, POSTING_BENCH_START_UTC + 50);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    approval_kit_answer(test, watch_sys_live);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    watch_sys_tick(test, 1);
}

static uint32_t watch_sys_looks(void) {
    return approval_kit_count(CHANNELS_WATCH_STARTED);
}

static uint32_t watch_sys_alerts(uint8_t kind) {
    const posting_alerts_state *alerts = posting_bench_alerts(approval_kit_bench());
    uint32_t found = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (alerts->records[slot].active != 0 && alerts->records[slot].kind == kind) found += 1u;
    }
    return found;
}

static bool watch_sys_deletion_told(void) {
    const posting_alerts_state *alerts = posting_bench_alerts(approval_kit_bench());
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active == 0 || record->kind != POSTING_ALERT_PUB_ATTENTION) continue;
        if (record->reason == EDITORIAL_FOLLOW_ALERT_FAILED) return true;
    }
    return false;
}

static void t_watch_sys_a_look_after_a_restart_gets_its_token(ctest_t *test) {
    watch_sys_sent(test);
    approval_kit_restart(test);
    watch_sys_tick(test, 1);
    watch_sys_tick(test, WATCH_SYS_LATER_S);
    CHECK_EQ_U64(test, watch_sys_looks(), 1);
    watch_sys_answer(test, 0, WATCH_SYS_NO_TOKEN, "");
    watch_sys_tick(test, 1);
    CHECK_EQ_U64(test, e2e_count_token_calls(approval_kit_bench()), 2);
    CHECK_EQ_I64(test, e2e_give_token(approval_kit_bench()), EVSTEP_DONE);
    watch_sys_tick(test, 70);
    CHECK_EQ_U64(test, watch_sys_looks(), 2);
    watch_sys_answer(test, 200, 0, watch_sys_live);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_CONFIRMED), 1);
    CHECK_EQ_U64(test, posting_alerts_active(posting_bench_alerts(approval_kit_bench())), 0);
}

static void watch_sys_new_draft(ctest_t *test) {
    watch_sys_sent(test);
    approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, watch_sys_new_text));
    CHECK_EQ_U64(test, approval_kit_post()->revision, 3);
}

static void t_watch_sys_a_rejected_draft_leaves_the_live_post_watched(ctest_t *test) {
    watch_sys_new_draft(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ""));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_WITHDRAWN), 0);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_OP), 0);
    watch_sys_tick(test, WATCH_SYS_LATER_S);
    CHECK_EQ_U64(test, watch_sys_looks(), 1);
}

static void watch_sys_withdraw(ctest_t *test) {
    watch_sys_new_draft(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void watch_sys_quiet(ctest_t *test) {
    for (uint32_t day = 0; day < 3u; day++) watch_sys_tick(test, 86400);
    CHECK_EQ_U64(test, watch_sys_looks(), 0);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK_EQ_U64(test, watch_sys_alerts(POSTING_ALERT_POST_GONE), 0);
}

static void t_watch_sys_a_withdrawn_post_with_a_newer_draft_is_not_missed(ctest_t *test) {
    watch_sys_withdraw(test);
    watch_sys_answer(test, 200, 0, "{}");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_CLOSED), 1);
    watch_sys_quiet(test);
    CHECK_EQ_U64(test, posting_alerts_active(posting_bench_alerts(approval_kit_bench())), 0);
}

static void t_watch_sys_a_refused_deletion_keeps_its_own_alert(ctest_t *test) {
    watch_sys_withdraw(test);
    watch_sys_answer(test, 400, 0, "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\"}}");
    CHECK(test, watch_sys_deletion_told());
    watch_sys_quiet(test);
    approval_kit_restart(test);
    CHECK(test, watch_sys_deletion_told());
}

static void t_watch_sys_a_lost_deletion_keeps_its_own_alert(ctest_t *test) {
    watch_sys_withdraw(test);
    watch_sys_answer(test, 503, 0, "{}");
    CHECK_EQ_U64(test, watch_sys_alerts(POSTING_ALERT_UNKNOWN_GAVE_UP), 1);
    watch_sys_quiet(test);
    approval_kit_restart(test);
    CHECK_EQ_U64(test, watch_sys_alerts(POSTING_ALERT_UNKNOWN_GAVE_UP), 1);
}

CTEST_SUITE("posting_watch_system",
            {"a_look_after_a_restart_gets_its_token", t_watch_sys_a_look_after_a_restart_gets_its_token},
            {"a_rejected_draft_leaves_the_live_post_watched", t_watch_sys_a_rejected_draft_leaves_the_live_post_watched},
            {"a_withdrawn_post_with_a_newer_draft_is_not_missed",
             t_watch_sys_a_withdrawn_post_with_a_newer_draft_is_not_missed},
            {"a_refused_deletion_keeps_its_own_alert", t_watch_sys_a_refused_deletion_keeps_its_own_alert},
            {"a_lost_deletion_keeps_its_own_alert", t_watch_sys_a_lost_deletion_keeps_its_own_alert})
