#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { RIGHT_BOT = 1, RIGHT_ROWS = 8, RIGHT_DAY_S = 86400, RIGHT_SEEN_BYTES = 17, RIGHT_CAN_EDIT = EDITORIAL_CHAN_CAN_EDIT,
       RIGHT_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct right_row {
    uint16_t flags;
    bool moves;
    bool is_seen;
} right_row;

typedef struct right_report {
    editorial_pub_live_report fact;
    char number[RIGHT_SEEN_BYTES + 1];
} right_report;

static const char RIGHT_WRONG[] = ",\"outcome\":\"online\",\"message\":\"42\"";
static const char RIGHT_OTHER[] = ",\"outcome\":\"online\",\"message\":\"43\"";
static const char RIGHT_SOON[] = ",\"at\":\"now\"";
static const char RIGHT_NEW[] = "{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char RIGHT_ELSEWHERE[] = ",\"outcome\":\"online\",\"url\":\"https://t.me/c/5556667778/43\"";

static void right_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
}

static bool right_resolve(ctest_t *test, uint32_t revision, const char *more) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char args[200];
    char hex[2 * EDITORIAL_ID_BYTES + 1];
    (void)publications_key(approval_kit_post()->post_id, revision, RIGHT_BOT, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static bool right_alert(ctest_t *test, const char *words) {
    return approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(words);
}

static void right_seen(ctest_t *test, uint32_t revision, const char *number) {
    right_report report = {.fact = {.live_utc = POSTING_BENCH_START_UTC + 9000, .remote_id_bytes = RIGHT_SEEN_BYTES, .confirmed = 1u,
                                    .channel = RIGHT_BOT, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .sender = EDITORIAL_PUB_ACTOR_SYSTEM}};
    uint32_t bytes = (uint32_t)(offsetof(right_report, number) + RIGHT_SEEN_BYTES);
    (void)snprintf(report.number, sizeof report.number, "%s", number);
    (void)publications_key(approval_kit_post()->post_id, revision, RIGHT_BOT, report.fact.pub_id);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_PUB_LIVE_REPORT, &report, bytes), EVSTEP_DONE);
    right_wait(test);
}

static void right_new_text(ctest_t *test, uint32_t days) {
    approval_kit_event(test, APPROVAL_KIT_START + (int64_t)days * RIGHT_DAY_S, 1);
    right_wait(test);
    CHECK_EQ_U64(test, approval_kit_post()->revision, days + 1u);
    CHECK(test, approval_kit_approve(test) && approval_kit_says("Simple has changed nothing"));
    right_wait(test);
}

static void right_mistyped(ctest_t *test, uint16_t flags) {
    static const e2e_answer_spec lost = {.status = 502u, .outcome = 0u, .exchanged = 1u, .body = "{\"bad\":true}"};
    approval_kit_open(test, RIGHT_BOT, flags);
    approval_kit_schedule(test, RIGHT_BOT, POSTING_BENCH_START_UTC + 60);
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    right_wait(test);
    CHECK(test, right_resolve(test, 1u, RIGHT_WRONG));
    CHECK(test, !right_resolve(test, 1u, RIGHT_OTHER));
    right_new_text(test, 1u);
}

static void right_put_right(ctest_t *test, const right_row *row) {
    right_mistyped(test, row->flags);
    CHECK(test, right_alert(test, "look first whether message 42 is this post,"));
    CHECK(test, approval_kit_says("; if this post has another number, give resolve that number as message"));
    CHECK(test, right_resolve(test, 2u, RIGHT_OTHER));
    CHECK(test, approval_kit_says("Simple has message 43 noted for it, a number typed by hand."));
    right_wait(test);
    if (row->is_seen) right_seen(test, 1u, "-1009998887776:42");
    if (row->is_seen) right_seen(test, 2u, "-1009998887776:43");
    if (row->moves) approval_kit_move_place(test);
    approval_kit_restart(test);
    right_wait(test);
    CHECK(test, right_alert(test, "alerts: 0 "));
}

static void right_nothing_left(ctest_t *test) {
    right_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "/deleteMessage"));
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
}

static right_row right_row_of(uint32_t index) {
    return (right_row){.flags = (index & 1u) != 0 ? RIGHT_CAN_BOTH : RIGHT_CAN_EDIT, .moves = (index & 2u) != 0, .is_seen = (index & 4u) != 0};
}

static void right_taken_down(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("Simple has deleted nothing"));
    CHECK(test, approval_kit_says("Look first whether message 43 is this post;") && !approval_kit_says("message 42"));
    right_nothing_left(test);
    CHECK(test, right_alert(test, "look first whether message 43 is this post,") && !approval_kit_says("message 42"));
    approval_kit_restart(test);
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    right_nothing_left(test);
    CHECK(test, approval_kit_deleted_by_hand(test));
    CHECK(test, right_alert(test, "alerts: 0 "));
}

static void t_right_number_is_never_deleted(ctest_t *test) {
    for (uint32_t index = 0; index < RIGHT_ROWS; index++) {
        const right_row row = right_row_of(index);
        right_put_right(test, &row);
        right_taken_down(test);
    }
}

static void t_right_number_is_never_changed(ctest_t *test) {
    for (uint32_t index = 0; index < RIGHT_ROWS; index++) {
        const right_row row = right_row_of(index);
        right_put_right(test, &row);
        right_new_text(test, 2u);
        right_nothing_left(test);
        CHECK(test, right_alert(test, "look first whether message 43 is this post,") && !approval_kit_says("message 42"));
        CHECK(test, right_resolve(test, 3u, ",\"outcome\":\"online\""));
        CHECK(test, approval_kit_says("Simple has message 43 noted for it"));
        right_nothing_left(test);
    }
}

static void t_right_number_must_be_in_the_same_place(ctest_t *test) {
    right_mistyped(test, RIGHT_CAN_BOTH);
    CHECK(test, !right_resolve(test, 2u, RIGHT_ELSEWHERE) && approval_kit_says("not a message in the place"));
    CHECK(test, right_alert(test, "look first whether message 42 is this post,"));
    right_nothing_left(test);
}

static void t_right_number_without_one_keeps_the_known(ctest_t *test) {
    right_mistyped(test, RIGHT_CAN_BOTH);
    CHECK(test, right_resolve(test, 2u, "") && approval_kit_says("Look first whether message 42 is this post;"));
    CHECK(test, approval_kit_says("(with its number as message, if it is another one)"));
    CHECK(test, !right_resolve(test, 2u, ",\"outcome\":\"not_online\",\"message\":\"43\"") && !approval_kit_says("message 43"));
    CHECK(test, right_resolve(test, 2u, ",\"outcome\":\"online\"") && approval_kit_says("Simple has message 42 noted for it"));
    right_nothing_left(test);
}

static void right_send_again(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_deleted_by_hand(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"A new post\"") && approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, RIGHT_SOON));
    right_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    approval_kit_answer(test, RIGHT_NEW);
    right_wait(test);
    approval_kit_restart(test);
}

static void t_right_number_of_a_new_post_is_our_own(ctest_t *test) {
    right_mistyped(test, RIGHT_CAN_BOTH);
    CHECK(test, right_resolve(test, 2u, RIGHT_OTHER));
    right_wait(test);
    right_send_again(test);
    approval_kit_event(test, APPROVAL_KIT_START + 2 * RIGHT_DAY_S, 1);
    right_wait(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"A newer text\"") && approval_kit_approve(test));
    right_wait(test);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
    approval_kit_answer(test, RIGHT_NEW);
    right_wait(test);
    approval_kit_restart(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && !approval_kit_says("Simple has deleted nothing"));
    right_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 4);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/deleteMessage"));
}

CTEST_SUITE("posting_right_number",
            {"is_never_deleted", t_right_number_is_never_deleted},
            {"is_never_changed", t_right_number_is_never_changed},
            {"of_a_new_post_is_our_own", t_right_number_of_a_new_post_is_our_own},
            {"must_be_in_the_same_place", t_right_number_must_be_in_the_same_place},
            {"without_one_keeps_the_known", t_right_number_without_one_keeps_the_known})
