#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { REJECTED_SERVICES = 3, REJECTED_CLOCKS = 3, REJECTED_CHANGES = 2, REJECTED_ROUNDS = 5, REJECTED_HIDDEN = 4,
       REJECTED_CANCELLED = 3, REJECTED_PUBLISHED = 1, REJECTED_PAGE = 4,
       REJECTED_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct rejected_online {
    const char *body;
    const char *deletion;
    const char *deleted;
    const char *refusal;
    uint8_t channel;
    uint8_t reserved[7];
} rejected_online;

static const rejected_online rejected_onlines[REJECTED_SERVICES] = {
    {"{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}", "/deleteMessage",
     "{\"ok\":true,\"result\":true}",
     "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message can't be edited\"}", 1, {0}},
    {"{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}", "DELETE", "{}",
     "{\"error\":{\"code\":400,\"message\":\"Invalid value\",\"status\":\"INVALID_ARGUMENT\"}}", 3, {0}},
    {"{\"id\":\"101\",\"post_id\":\"100000000001_42\"}", "DELETE", "{\"success\":true}",
     "{\"error\":{\"message\":\"Invalid parameter\",\"type\":\"OAuthException\",\"code\":100}}", 4, {0}},
};

static const uint32_t rejected_clocks[REJECTED_CLOCKS] = {1, 5, 14};

static void rejected_rounds(ctest_t *test, uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) approval_kit_run_to_call(test);
}

static void rejected_live(ctest_t *test, const rejected_online *online, uint16_t flags) {
    approval_kit_open(test, online->channel, REJECTED_CAN_BOTH);
    approval_kit_schedule(test, online->channel, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, online->body);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and dance till late\""));
    if (flags != REJECTED_CAN_BOTH) {
        const e2e_chan_spec chan = {.channel = online->channel, .mode = 1, .service = online->channel, .flags = flags, .image_max = 4};
        CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE);
    }
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ""));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("changes the post that is live"));
    CHECK(test, approval_kit_says("The new text was rejected and does not go out. To take the post down, call withdraw."));
}

static bool rejected_is_deleted(const rejected_online *online) { return e2e_area_has_request_text(approval_kit_bench(), online->deletion); }

static void rejected_is_settled(ctest_t *test, const rejected_online *online) {
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, rejected_is_deleted(online));
    approval_kit_answer(test, online->deleted);
    rejected_rounds(test, REJECTED_ROUNDS);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_WITHDRAWN_STATE);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && !approval_kit_says("by hand"));
    rejected_rounds(test, REJECTED_ROUNDS);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void rejected_hide(ctest_t *test) { approval_kit_event(test, APPROVAL_KIT_START, REJECTED_HIDDEN); }

static void rejected_cancel(ctest_t *test) { approval_kit_event(test, APPROVAL_KIT_START, REJECTED_CANCELLED); }

static void rejected_withdraws(ctest_t *test, const rejected_online *online, uint32_t clock, bool hides) {
    rejected_live(test, online, REJECTED_CAN_BOTH);
    if (hides) rejected_hide(test);
    approval_kit_restart(test);
    rejected_rounds(test, rejected_clocks[clock]);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    rejected_is_settled(test, online);
}

static void t_rejected_correction_leaves_withdraw_open(ctest_t *test) {
    for (uint32_t row = 0; row < REJECTED_SERVICES * REJECTED_CLOCKS * 2u; row++) {
        rejected_withdraws(test, &rejected_onlines[row % REJECTED_SERVICES], row / REJECTED_SERVICES % REJECTED_CLOCKS,
                           row >= REJECTED_SERVICES * REJECTED_CLOCKS);
    }
}

static void t_rejected_correction_and_an_event_that_ends_go_down(ctest_t *test) {
    static void (*const changes[REJECTED_CHANGES])(ctest_t *test) = {rejected_cancel, approval_kit_remove_event};
    for (uint32_t row = 0; row < REJECTED_SERVICES * REJECTED_CHANGES; row++) {
        const rejected_online *online = &rejected_onlines[row % REJECTED_SERVICES];
        rejected_live(test, online, REJECTED_CAN_BOTH);
        approval_kit_restart(test);
        changes[row / REJECTED_SERVICES](test);
        approval_kit_run_to_call(test);
        rejected_is_settled(test, online);
    }
}

static void t_rejected_first_draft_has_nothing_to_withdraw(ctest_t *test) {
    for (uint32_t row = 0; row < REJECTED_SERVICES; row++) {
        approval_kit_open(test, rejected_onlines[row].channel, REJECTED_CAN_BOTH);
        approval_kit_draft(test, rejected_onlines[row].channel);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ""));
        CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        CHECK(test, approval_kit_says("this post was rejected, so there is nothing to withdraw"));
        rejected_cancel(test);
        rejected_rounds(test, REJECTED_ROUNDS);
        CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_REJECTED_STATE);
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
    }
}

static bool rejected_alerts_say(ctest_t *test, const char *words) {
    return approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(words);
}

static void t_rejected_where_nothing_can_be_deleted_names_the_person(ctest_t *test) {
    for (uint32_t row = 0; row < REJECTED_SERVICES; row++) {
        rejected_live(test, &rejected_onlines[row], EDITORIAL_CHAN_CAN_EDIT);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        CHECK(test, approval_kit_says("by hand"));
        rejected_rounds(test, REJECTED_ROUNDS);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
        CHECK(test, rejected_alerts_say(test, "by hand"));
        CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        CHECK(test, rejected_alerts_say(test, "alerts: 1 "));
        CHECK(test, approval_kit_deleted_by_hand(test));
        CHECK(test, rejected_alerts_say(test, "alerts: 0 "));
    }
}

static void rejected_after_a_refusal(ctest_t *test, const rejected_online *online) {
    const e2e_answer_spec refusal = {.status = 400, .exchanged = 1, .body = online->refusal};
    approval_kit_open(test, online->channel, REJECTED_CAN_BOTH);
    approval_kit_schedule(test, online->channel, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, online->body);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and dance till late\""));
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &refusal), EVSTEP_DONE);
    rejected_rounds(test, 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says("the channel's answer was lost"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and dance till dawn\""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ""));
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_rejected_after_a_refused_correction_goes_down(ctest_t *test) {
    for (uint32_t row = 0; row < REJECTED_SERVICES; row++) {
        const rejected_online *online = &rejected_onlines[row];
        rejected_after_a_refusal(test, online);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 3);
        CHECK(test, rejected_is_deleted(online));
        approval_kit_answer(test, online->deleted);
        rejected_rounds(test, REJECTED_ROUNDS);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
    }
}

static void rejected_later_start(ctest_t *test) { approval_kit_event(test, APPROVAL_KIT_START + 3600, REJECTED_PUBLISHED); }

static void rejected_arrives(ctest_t *test, const rejected_online *online) {
    approval_kit_answer(test, online->channel == REJECTED_PAGE ? "{\"id\":\"100000000001_42\"}" : online->body);
}

static void rejected_on_its_way(ctest_t *test, const rejected_online *online, void (*changes)(ctest_t *test)) {
    approval_kit_open(test, online->channel, REJECTED_CAN_BOTH);
    approval_kit_schedule_pictures(test, online->channel, online->channel == REJECTED_PAGE ? 0 : 1, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
    changes(test);
    rejected_rounds(test, 1);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and dance till late\""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ""));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says("Wait: it is being sent right now. If it arrives, Simple deletes it"));
}

static void t_rejected_while_the_first_text_is_on_its_way_goes_down(ctest_t *test) {
    for (uint32_t row = 0; row < REJECTED_SERVICES; row++) {
        rejected_on_its_way(test, &rejected_onlines[row], rejected_later_start);
        rejected_arrives(test, &rejected_onlines[row]);
        approval_kit_run_to_call(test);
        rejected_is_settled(test, &rejected_onlines[row]);
    }
}

static void t_rejected_on_its_way_to_another_place_names_the_person(ctest_t *test) {
    for (uint32_t row = 0; row < REJECTED_SERVICES; row++) {
        rejected_on_its_way(test, &rejected_onlines[row], approval_kit_move_place);
        rejected_arrives(test, &rejected_onlines[row]);
        rejected_rounds(test, REJECTED_ROUNDS);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
        CHECK(test, rejected_alerts_say(test, "alerts: 1 ") && approval_kit_says("by hand"));
    }
}

CTEST_SUITE("posting_rejected_live", {"correction_leaves_withdraw_open", t_rejected_correction_leaves_withdraw_open},
            {"correction_and_an_event_that_ends_go_down", t_rejected_correction_and_an_event_that_ends_go_down},
            {"after_a_refused_correction_goes_down", t_rejected_after_a_refused_correction_goes_down},
            {"first_draft_has_nothing_to_withdraw", t_rejected_first_draft_has_nothing_to_withdraw},
            {"while_the_first_text_is_on_its_way_goes_down", t_rejected_while_the_first_text_is_on_its_way_goes_down},
            {"on_its_way_to_another_place_names_the_person", t_rejected_on_its_way_to_another_place_names_the_person},
            {"where_nothing_can_be_deleted_names_the_person", t_rejected_where_nothing_can_be_deleted_names_the_person})
