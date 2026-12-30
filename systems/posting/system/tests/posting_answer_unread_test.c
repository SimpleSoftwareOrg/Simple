#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/https.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { UNREAD_SOON = POSTING_BENCH_START_UTC + 50, UNREAD_STEP_S = 300, UNREAD_ROUNDS = 6,
       UNREAD_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

static const char UNREAD_ONLINE[] = "{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static uint32_t unread_calls(uint16_t operation) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    uint32_t count = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        outcall_go item;
        if (rec.head.kind == CHANNELS_OUTCALL_GO && rec.head.len == sizeof item) {
            memcpy(&item, rec.payload, sizeof item);
            if (item.operation == operation) count += 1u;
        }
        offset += rec.size;
    }
    return count;
}

static void unread_wait(ctest_t *test) {
    for (uint32_t round = 0; round < UNREAD_ROUNDS; round++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, UNREAD_STEP_S), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
    }
}

static void unread_answer(ctest_t *test, uint8_t outcome, uint16_t status) {
    const e2e_answer_spec answer = {.status = status, .outcome = outcome, .exchanged = 1u, .body = ""};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    unread_wait(test);
}

static void unread_to_the_first_call(ctest_t *test) {
    approval_kit_open(test, 1u, UNREAD_CAN_BOTH);
    approval_kit_schedule(test, 1u, UNREAD_SOON);
    approval_kit_run_to_call(test);
}

static void unread_sent(ctest_t *test, uint8_t outcome, uint16_t status) {
    unread_to_the_first_call(test);
    unread_answer(test, outcome, status);
    CHECK_EQ_U64(test, unread_calls(CHANNELS_OP_SEND), 1u);
}

static void unread_row_says_look(ctest_t *test, bool is_edit) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says(is_edit ? "the channel's answer was lost; the old text is online, the new one may be"
                                          : "the channel gave no clear answer; the post may be online"));
    if (is_edit) CHECK(test, !approval_kit_says("the post may be online"));
    CHECK(test, approval_kit_says("action=resolve") && !approval_kit_says("it was refused"));
}

static void unread_is_sent_once(ctest_t *test, uint8_t outcome) {
    unread_sent(test, outcome, 200u);
    unread_row_says_look(test, false);
    (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    unread_wait(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("call resolve"));
    (void)approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Rewritten\"");
    CHECK(test, approval_kit_says("this post may already be online"));
    CHECK(test, !approval_kit_approve(test));
    (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    unread_wait(test);
    CHECK_EQ_U64(test, unread_calls(CHANNELS_OP_SEND), 1u);
    unread_row_says_look(test, false);
}

static void t_unread_an_answer_too_large_is_a_lost_answer(ctest_t *test) { unread_is_sent_once(test, HTTPS_TOO_LARGE); }

static void t_unread_an_answer_without_room_is_a_lost_answer(ctest_t *test) { unread_is_sent_once(test, HTTPS_NO_ROOM); }

static void t_unread_a_refusal_for_its_size_stays_one(ctest_t *test) {
    unread_sent(test, HTTPS_TOO_LARGE, 413u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("refused"));
    CHECK(test, !approval_kit_says("the channel gave no clear answer"));
}

static void unread_goes_live(ctest_t *test) {
    unread_to_the_first_call(test);
    approval_kit_answer(test, UNREAD_ONLINE);
    unread_wait(test);
}

static void unread_deletion_says_look(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("the channel's answer to a deletion was lost") && approval_kit_says("do=look at the channel"));
}

static void t_unread_a_deletion_is_asked_only_once(ctest_t *test) {
    unread_goes_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
    unread_answer(test, HTTPS_TOO_LARGE, 200u);
    unread_deletion_says_look(test);
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("Simple has deleted nothing with this call"));
    unread_wait(test);
    CHECK_EQ_U64(test, unread_calls(CHANNELS_OP_DELETE), 1u);
    CHECK_EQ_U64(test, unread_calls(CHANNELS_OP_SEND), 1u);
}

static void t_unread_a_change_is_asked_only_once(ctest_t *test) {
    unread_goes_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second\""));
    CHECK(test, approval_kit_approve(test));
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, UNREAD_STEP_S), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
    unread_answer(test, HTTPS_TOO_LARGE, 200u);
    unread_row_says_look(test, true);
    (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    unread_wait(test);
    unread_row_says_look(test, true);
    CHECK_EQ_U64(test, unread_calls(CHANNELS_OP_EDIT), 1u);
    CHECK_EQ_U64(test, unread_calls(CHANNELS_OP_SEND), 1u);
}

CTEST_SUITE("posting_answer_unread",
            {"an_answer_too_large_is_a_lost_answer", t_unread_an_answer_too_large_is_a_lost_answer},
            {"an_answer_without_room_is_a_lost_answer", t_unread_an_answer_without_room_is_a_lost_answer},
            {"a_refusal_for_its_size_stays_one", t_unread_a_refusal_for_its_size_stays_one},
            {"a_deletion_is_asked_only_once", t_unread_a_deletion_is_asked_only_once},
            {"a_change_is_asked_only_once", t_unread_a_change_is_asked_only_once})
