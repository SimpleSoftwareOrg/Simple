#include "systems/posting/system/tests/posting_approval_kit.h"

enum { HIDDEN_SERVICES = 3, HIDDEN_STATUS = 4, HIDDEN_CANCELLED = 3, HIDDEN_SHOWN = 1, HIDDEN_COMPLETED = 2, HIDDEN_ROUNDS = 5,
       HIDDEN_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct hidden_online {
    const char *body;
    const char *deletion;
    uint8_t channel;
    uint8_t reserved[7];
} hidden_online;

static const hidden_online hidden_onlines[HIDDEN_SERVICES] = {
    {"{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}", "/deleteMessage", 1, {0}},
    {"{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}", "DELETE", 3, {0}},
    {"{\"id\":\"101\",\"post_id\":\"100000000001_42\"}", "DELETE", 4, {0}},
};

static void hidden_rounds(ctest_t *test) {
    for (uint32_t round = 0; round < HIDDEN_ROUNDS; round++) approval_kit_run_to_call(test);
}

static void hidden_live(ctest_t *test, const hidden_online *online) {
    approval_kit_open(test, online->channel, HIDDEN_CAN_BOTH);
    approval_kit_schedule(test, online->channel, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, online->body);
    hidden_rounds(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void hidden_edit(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and dance till late\""));
}

static void hidden_answered(ctest_t *test, const hidden_online *online) { approval_kit_answer(test, online->body); }

static void hidden_waits(ctest_t *test, const hidden_online *online) {
    hidden_live(test, online);
    hidden_edit(test);
}

static void hidden_approved(ctest_t *test, const hidden_online *online) {
    hidden_waits(test, online);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), online->channel, 0), EVSTEP_DONE);
    CHECK(test, approval_kit_approve(test));
}

static void hidden_under_way(ctest_t *test, const hidden_online *online) {
    hidden_waits(test, online);
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void hidden_first_send(ctest_t *test, const hidden_online *online) {
    approval_kit_open(test, online->channel, HIDDEN_CAN_BOTH);
    approval_kit_schedule(test, online->channel, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
}

static void hidden_hide(ctest_t *test) { approval_kit_event(test, APPROVAL_KIT_START, HIDDEN_STATUS); }

static void hidden_cancel(ctest_t *test) { approval_kit_event(test, APPROVAL_KIT_START, HIDDEN_CANCELLED); }

typedef struct hidden_stage {
    void (*open)(ctest_t *test, const hidden_online *online);
    void (*after)(ctest_t *test, const hidden_online *online);
    uint8_t state;
    uint8_t reserved[7];
} hidden_stage;

static const hidden_stage hidden_stages[] = {
    {hidden_live, NULL, EDITORIAL_POST_SCHEDULED_STATE, {0}},
    {hidden_waits, NULL, EDITORIAL_POST_DRAFT, {0}},
    {hidden_approved, NULL, EDITORIAL_POST_STALE_STATE, {0}},
    {hidden_under_way, hidden_answered, EDITORIAL_POST_STALE_STATE, {0}},
    {hidden_first_send, hidden_answered, EDITORIAL_POST_STALE_STATE, {0}},
};

enum { HIDDEN_STAGES = sizeof hidden_stages / sizeof hidden_stages[0] };

static uint32_t hidden_then(ctest_t *test, const hidden_stage *stage, const hidden_online *online, void (*change)(ctest_t *test)) {
    uint32_t calls;
    stage->open(test, online);
    calls = approval_kit_calls();
    change(test);
    if (stage->after != NULL) stage->after(test, online);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), online->channel, 1), EVSTEP_DONE);
    hidden_rounds(test);
    return approval_kit_calls() - calls;
}

static bool hidden_is_deleted(const hidden_online *online) { return e2e_area_has_request_text(approval_kit_bench(), online->deletion); }

static void hidden_stays_online(ctest_t *test, const hidden_stage *stage, const hidden_online *online) {
    CHECK_EQ_U64(test, hidden_then(test, stage, online, hidden_hide), 0);
    CHECK(test, !hidden_is_deleted(online));
    CHECK_EQ_U64(test, approval_kit_post()->state, stage->state);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("reason=the event is hidden in the calendar; its post is still online"));
    CHECK(test, approval_kit_says("do=if it should not stay online, call withdraw to take it down"));
}

static void t_hidden_a_live_post_stays_online(ctest_t *test) {
    for (uint32_t row = 0; row < HIDDEN_STAGES * HIDDEN_SERVICES; row++) {
        hidden_stays_online(test, &hidden_stages[row / HIDDEN_SERVICES], &hidden_onlines[row % HIDDEN_SERVICES]);
    }
}

static void t_hidden_only_withdraw_takes_it_down(ctest_t *test) {
    for (uint32_t row = 0; row < HIDDEN_STAGES * HIDDEN_SERVICES; row++) {
        const hidden_online *online = &hidden_onlines[row % HIDDEN_SERVICES];
        hidden_stays_online(test, &hidden_stages[row / HIDDEN_SERVICES], online);
        approval_kit_restart(test);
        hidden_rounds(test);
        CHECK(test, !hidden_is_deleted(online));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        hidden_rounds(test);
        CHECK(test, hidden_is_deleted(online));
    }
}

static void hidden_goes_down(ctest_t *test, uint32_t row, void (*change)(ctest_t *test)) {
    const hidden_online *online = &hidden_onlines[row % HIDDEN_SERVICES];
    CHECK_EQ_U64(test, hidden_then(test, &hidden_stages[row / HIDDEN_SERVICES], online, change), 1);
    CHECK(test, hidden_is_deleted(online));
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_WITHDRAWN_STATE);
    CHECK(test, !approval_kit_approve(test));
}

static void t_hidden_a_cancelled_event_takes_its_post_down(ctest_t *test) {
    for (uint32_t row = 0; row < HIDDEN_STAGES * HIDDEN_SERVICES; row++) hidden_goes_down(test, row, hidden_cancel);
}

static void t_hidden_a_removed_event_takes_its_post_down(ctest_t *test) {
    for (uint32_t row = 0; row < HIDDEN_STAGES * HIDDEN_SERVICES; row++) hidden_goes_down(test, row, approval_kit_remove_event);
}

static void t_hidden_and_cancelled_later_goes_down(ctest_t *test) {
    for (uint32_t row = 0; row < HIDDEN_STAGES * HIDDEN_SERVICES; row++) {
        const hidden_online *online = &hidden_onlines[row % HIDDEN_SERVICES];
        hidden_stays_online(test, &hidden_stages[row / HIDDEN_SERVICES], online);
        approval_kit_restart(test);
        hidden_cancel(test);
        hidden_rounds(test);
        CHECK(test, hidden_is_deleted(online));
        CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_WITHDRAWN_STATE);
    }
}

static void hidden_never_goes_out(ctest_t *test, const hidden_online *online, uint32_t row) {
    const bool is_due = (row & 1u) != 0;
    approval_kit_open(test, online->channel, HIDDEN_CAN_BOTH);
    if (is_due) CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), online->channel, 0), EVSTEP_DONE);
    approval_kit_schedule(test, online->channel, POSTING_BENCH_START_UTC + (is_due ? 50 : 40000));
    if (is_due) hidden_rounds(test);
    hidden_hide(test);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), online->channel, 1), EVSTEP_DONE);
    hidden_rounds(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, approval_kit_post()->state != EDITORIAL_POST_SCHEDULED_STATE);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says("its post is still online"));
}

static void t_hidden_a_post_not_yet_sent_never_goes_out(ctest_t *test) {
    for (uint32_t row = 0; row < HIDDEN_SERVICES * 2u; row++) hidden_never_goes_out(test, &hidden_onlines[row / 2u], row);
}

static bool hidden_is_told(ctest_t *test) {
    hidden_rounds(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says("the event is hidden");
}

static void t_hidden_is_told_only_while_it_is_hidden(ctest_t *test) {
    hidden_live(test, &hidden_onlines[0]);
    hidden_hide(test);
    CHECK(test, hidden_is_told(test));
    approval_kit_event(test, APPROVAL_KIT_START, HIDDEN_SHOWN);
    CHECK(test, !hidden_is_told(test));
    approval_kit_event(test, APPROVAL_KIT_START, HIDDEN_COMPLETED);
    CHECK(test, !hidden_is_told(test));
    hidden_hide(test);
    CHECK(test, hidden_is_told(test));
    approval_kit_event(test, APPROVAL_KIT_START, HIDDEN_COMPLETED);
    CHECK(test, !hidden_is_told(test));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

CTEST_SUITE("posting_hidden_live", {"is_told_only_while_it_is_hidden", t_hidden_is_told_only_while_it_is_hidden},
            {"a_post_not_yet_sent_never_goes_out", t_hidden_a_post_not_yet_sent_never_goes_out},
            {"a_live_post_stays_online", t_hidden_a_live_post_stays_online},
            {"only_withdraw_takes_it_down", t_hidden_only_withdraw_takes_it_down},
            {"a_cancelled_event_takes_its_post_down", t_hidden_a_cancelled_event_takes_its_post_down},
            {"a_removed_event_takes_its_post_down", t_hidden_a_removed_event_takes_its_post_down},
            {"and_cancelled_later_goes_down", t_hidden_and_cancelled_later_goes_down})
