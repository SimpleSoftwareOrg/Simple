#include <stdio.h>
#include <string.h>

#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { PLACE_BOT = 1, PLACE_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE,
       PLACE_SOON = POSTING_BENCH_START_UTC + 60, PLACE_LATER_S = 3600 };

static const char PLACE_ONE[] = "@example_one";
static const char PLACE_OTHER[] = "@example_other";
static const char PLACE_ANSWER[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"username\":\"example_one\",\"type\":\"channel\"}}}";
static const char PLACE_OTHER_ANSWER[] =
    "{\"ok\":true,\"result\":{\"message_id\":43,\"chat\":{\"id\":-1005556667778,\"username\":\"example_other\",\"type\":\"channel\"}}}";
static const char PLACE_DELETED[] = "{\"ok\":true,\"result\":true}";
static const char PLACE_LOOK[] = "Look at the destination this channel had when the message went out on ";
static const char PLACE_NOT_NOW[] = ", not at the one it has now.";
static const char PLACE_CHANGED[] = " The destination was changed on ";
static const char PLACE_AGAIN[] = ",\"outcome\":\"send_again\"";
static const char PLACE_NUMBER[] = ",\"outcome\":\"online\",\"message\":\"42\"";
static const char PLACE_ELSEWHERE[] = ",\"outcome\":\"online\",\"message\":\"42\",\"url\":\"https://t.me/example_other/42\"";
static const char PLACE_GONE[] = ",\"outcome\":\"not_online\"";

static void place_open(ctest_t *test, uint16_t flags) {
    approval_kit_open(test, PLACE_BOT, flags);
    approval_kit_set_place(test, PLACE_ONE);
    approval_kit_schedule(test, PLACE_BOT, PLACE_SOON);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void place_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
}

static void place_lose(ctest_t *test) {
    static const e2e_answer_spec lost = {.status = 502u, .outcome = 0u, .exchanged = 1u, .body = "{\"bad\":true}"};
    place_open(test, PLACE_CAN_BOTH);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    place_wait(test);
}

static bool place_resolve(ctest_t *test, const char *more) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char args[160];
    char hex[33];
    (void)publications_key(approval_kit_post()->post_id, 1u, PLACE_BOT, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void place_withdraw_deletes(ctest_t *test, uint32_t calls) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/deleteMessage"));
    approval_kit_answer(test, PLACE_DELETED);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 0 "));
}

static void t_place_a_lost_send_names_the_old_destination(ctest_t *test) {
    place_lose(test);
    CHECK(test, place_resolve(test, ""));
    CHECK(test, !approval_kit_says(PLACE_LOOK));
    approval_kit_set_place(test, PLACE_OTHER);
    for (uint32_t round = 0; round < 2u; round++) {
        CHECK(test, place_resolve(test, ""));
        CHECK(test, approval_kit_says(PLACE_LOOK));
        CHECK(test, approval_kit_says(PLACE_NOT_NOW));
        CHECK(test, approval_kit_says(PLACE_CHANGED));
        CHECK(test, !approval_kit_says(PLACE_ONE));
        approval_kit_restart(test);
    }
}

static void t_place_a_lost_send_does_not_go_again_elsewhere(ctest_t *test) {
    place_lose(test);
    approval_kit_set_place(test, PLACE_OTHER);
    for (uint32_t round = 0; round < 2u; round++) {
        CHECK(test, !place_resolve(test, PLACE_AGAIN));
        CHECK(test, approval_kit_says(PLACE_LOOK));
        CHECK(test, !approval_kit_approve(test));
        approval_kit_restart(test);
    }
    place_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    approval_kit_set_place(test, PLACE_ONE);
    CHECK(test, place_resolve(test, ""));
    CHECK(test, !approval_kit_says(PLACE_LOOK));
}

static void t_place_after_not_online_the_new_destination_counts(ctest_t *test) {
    place_lose(test);
    approval_kit_set_place(test, PLACE_OTHER);
    CHECK(test, place_resolve(test, PLACE_GONE));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Once more\""));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    place_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), PLACE_OTHER));
    approval_kit_answer(test, PLACE_OTHER_ANSWER);
    place_withdraw_deletes(test, 3u);
}

static void place_asks_no_more(ctest_t *test) {
    CHECK(test, !place_resolve(test, "") && !approval_kit_says("its number is not known"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says("action=resolve"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says("action=resolve"));
}

static void place_hand_deletes(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("Simple has deleted nothing"));
    CHECK(test, approval_kit_says("Look first whether message 42 is this post;"));
    place_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, approval_kit_deleted_by_hand(test));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
}

static void t_place_a_number_given_after_the_change_is_kept(ctest_t *test) {
    static const char *const LATER[] = {PLACE_OTHER, PLACE_ONE};
    for (uint32_t row = 0; row < 2u; row++) {
        place_lose(test);
        approval_kit_set_place(test, PLACE_OTHER);
        CHECK(test, !place_resolve(test, PLACE_ELSEWHERE) && approval_kit_says("not a message in the place"));
        CHECK(test, place_resolve(test, PLACE_NUMBER) && approval_kit_says("It is noted as message 42."));
        place_asks_no_more(test);
        approval_kit_set_place(test, LATER[row]);
        approval_kit_restart(test);
        place_asks_no_more(test);
        place_hand_deletes(test);
    }
}

static void t_place_changed_and_changed_back_counts_as_the_old_one(ctest_t *test) {
    place_open(test, PLACE_CAN_BOTH);
    approval_kit_answer(test, PLACE_ANSWER);
    approval_kit_set_place(test, PLACE_OTHER);
    approval_kit_event(test, APPROVAL_KIT_START + PLACE_LATER_S, 1);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    approval_kit_set_place(test, PLACE_ONE);
    place_withdraw_deletes(test, 2u);
}

static void t_place_a_channel_that_cannot_change_a_post_says_only_that(ctest_t *test) {
    static const uint16_t FLAGS[] = {EDITORIAL_CHAN_CAN_DELETE, PLACE_CAN_BOTH};
    for (uint32_t row = 0; row < 2u; row++) {
        place_open(test, FLAGS[row]);
        approval_kit_answer(test, PLACE_ANSWER);
        approval_kit_set_place(test, PLACE_OTHER);
        approval_kit_event(test, APPROVAL_KIT_START + PLACE_LATER_S, 1);
        approval_kit_run_to_call(test);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
        CHECK_EQ_U64(test, approval_kit_says("this channel cannot change a post that is online"), row == 0);
        CHECK_EQ_U64(test, approval_kit_says("this channel has another destination since then"), row != 0);
    }
}

CTEST_SUITE("posting_sent_place",
            {"a_channel_that_cannot_change_a_post_says_only_that", t_place_a_channel_that_cannot_change_a_post_says_only_that},
            {"a_lost_send_names_the_old_destination", t_place_a_lost_send_names_the_old_destination},
            {"a_lost_send_does_not_go_again_elsewhere", t_place_a_lost_send_does_not_go_again_elsewhere},
            {"a_number_given_after_the_change_is_kept", t_place_a_number_given_after_the_change_is_kept},
            {"after_not_online_the_new_destination_counts", t_place_after_not_online_the_new_destination_counts},
            {"changed_and_changed_back_counts_as_the_old_one", t_place_changed_and_changed_back_counts_as_the_old_one})
