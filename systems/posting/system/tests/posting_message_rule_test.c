#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { RULE_BOT = 1, RULE_SOON = POSTING_BENCH_START_UTC + 50, RULE_ROWS = 8, RULE_MOVE_S = 3600,
       RULE_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct rule_row {
    uint16_t flags;
    bool same_place;
    bool is_typed;
} rule_row;

static const char RULE_ONLINE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char RULE_NOTHING[] = "Simple has deleted nothing";

static void rule_pub_id(uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    memset(pub_id, 0, EDITORIAL_ID_BYTES);
    (void)publications_key(approval_kit_post()->post_id, 1u, RULE_BOT, pub_id);
}

static void rule_answer(ctest_t *test, uint16_t status, const char *body) {
    e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void rule_type_the_number(ctest_t *test) {
    char args[160] = "{\"pub_id\":\"";
    size_t used = strlen(args);
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    rule_pub_id(pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(args + used + 2u * index, sizeof args - used - 2u * index, "%02x", (unsigned)pub_id[index]);
    }
    used += 2u * EDITORIAL_ID_BYTES;
    (void)snprintf(args + used, sizeof args - used, "\",\"outcome\":\"online\",\"message\":\"42\"}");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
    approval_kit_run_to_call(test);
}

static void rule_go_live(ctest_t *test, const rule_row *row) {
    approval_kit_open(test, RULE_BOT, row->flags);
    approval_kit_schedule(test, RULE_BOT, RULE_SOON);
    approval_kit_run_to_call(test);
    rule_answer(test, row->is_typed ? 502u : 200u, row->is_typed ? "{\"bad\":true}" : RULE_ONLINE);
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
    if (row->is_typed) rule_type_the_number(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void rule_withdraw(ctest_t *test, bool is_deleted) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says(RULE_NOTHING) != is_deleted);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), is_deleted ? 2u : 1u);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/deleteMessage") == is_deleted);
}

static void rule_closes_by_hand(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1 "));
    approval_kit_restart(test);
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says(RULE_NOTHING));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, approval_kit_deleted_by_hand(test));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
}

static void t_rule_only_our_message_in_our_place_is_deleted(ctest_t *test) {
    uint32_t deleted = 0;
    for (uint32_t index = 0; index < RULE_ROWS; index++) {
        const rule_row row = {.flags = (index & 1u) != 0 ? RULE_CAN_BOTH : EDITORIAL_CHAN_CAN_EDIT, .same_place = (index & 2u) != 0,
                              .is_typed = (index & 4u) != 0};
        const bool is_deleted = row.flags == RULE_CAN_BOTH && row.same_place && !row.is_typed;
        rule_go_live(test, &row);
        if (!row.same_place) approval_kit_move_place(test);
        rule_withdraw(test, is_deleted);
        if (is_deleted) deleted += 1u;
        else rule_closes_by_hand(test);
    }
    CHECK_EQ_U64(test, deleted, 1);
}

static void rule_change(ctest_t *test, const rule_row *row, bool is_changed) {
    rule_go_live(test, row);
    approval_kit_event(test, APPROVAL_KIT_START + RULE_MOVE_S, 1);
    approval_kit_run_to_call(test);
    if (!row->same_place) approval_kit_move_place(test);
    CHECK_EQ_U64(test, approval_kit_post()->revision, 2);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_says("Simple has changed nothing") == ((row->is_typed || !row->same_place) && (row->flags & EDITORIAL_CHAN_CAN_EDIT) != 0));
    approval_kit_run_to_call(test);
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), is_changed ? 2u : 1u);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessage") == is_changed);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("Simple has changed nothing") != is_changed);
}

static void t_rule_only_our_message_in_our_place_is_changed(ctest_t *test) {
    uint32_t changed = 0;
    for (uint32_t index = 0; index < RULE_ROWS; index++) {
        const rule_row row = {.flags = (index & 1u) != 0 ? RULE_CAN_BOTH : EDITORIAL_CHAN_CAN_DELETE, .same_place = (index & 2u) != 0,
                              .is_typed = (index & 4u) != 0};
        const bool is_changed = row.flags == RULE_CAN_BOTH && row.same_place && !row.is_typed;
        rule_change(test, &row, is_changed);
        if (is_changed) changed += 1u;
    }
    CHECK_EQ_U64(test, changed, 1);
}

static uint32_t rule_queued(void) {
    return chan_sync_waiting(posting_bench_sync(approval_kit_bench()), RULE_BOT).total;
}

static void t_rule_a_change_left_to_a_person_is_never_queued(ctest_t *test) {
    const rule_row row = {.flags = RULE_CAN_BOTH, .same_place = true, .is_typed = true};
    uint32_t wanted;
    rule_go_live(test, &row);
    wanted = approval_kit_count(CHANNELS_OUTCALL_WANT);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), RULE_BOT, 0u), EVSTEP_DONE);
    approval_kit_event(test, APPROVAL_KIT_START + RULE_MOVE_S, 1);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_says("Simple has changed nothing"));
    CHECK_EQ_U64(test, rule_queued(), 0u);
    approval_kit_restart(test);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), RULE_BOT, 1u), EVSTEP_DONE);
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_OUTCALL_WANT), wanted);
    CHECK_EQ_U64(test, rule_queued(), 0u);
}

CTEST_SUITE("posting_message_rule",
            {"a_change_left_to_a_person_is_never_queued", t_rule_a_change_left_to_a_person_is_never_queued},
            {"only_our_message_in_our_place_is_deleted", t_rule_only_our_message_in_our_place_is_deleted},
            {"only_our_message_in_our_place_is_changed", t_rule_only_our_message_in_our_place_is_changed})
