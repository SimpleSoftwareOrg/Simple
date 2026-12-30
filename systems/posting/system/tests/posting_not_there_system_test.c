#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { THERE_BOT = 1, THERE_SOON = POSTING_BENCH_START_UTC + 50, THERE_BEGUN_S = 7400, THERE_MOVE_S = 86400, THERE_ID = 32,
       THERE_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

static const char THERE_FIRST[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char THERE_SECOND[] =
    "{\"ok\":true,\"result\":{\"message_id\":43,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char THERE_EVENT[] = "{\"event_id\":\"20000000000000000000000000000029\"}";
static const char THERE_OLD_START[] = "the change did not arrive; the post still names Friday, 15 January 2027 at 12:00 as its start";
static const char THERE_STAY_WAY[] = "delete it there by hand, then call resolve with pub_id=";
static const char THERE_BESIDE_WAY[] = " Until then the message counts as online. Do not call withdraw, it takes down the new text.";
static const char THERE_UNKNOWN[] = "Simple has deleted nothing: the number of this message is not known. Delete the message there by hand";

static const char THERE_IS_ONLINE[] = ",\"outcome\":\"online\"";
static const char THERE_NOT_ONLINE[] = ",\"outcome\":\"not_online\"";
static const char THERE_SEND_AGAIN[] = ",\"outcome\":\"send_again\"";

typedef struct there_call {
    const char *more;
    const char *said;
    uint32_t revision;
    uint32_t is_taken;
} there_call;

static const e2e_answer_spec there_lost = {.status = 502u, .exchanged = 1u, .body = "{\"bad\":true}"};
static const e2e_answer_spec there_refused = {.status = 400u, .exchanged = 1u,
                                              .body = "{\"ok\":false,\"error_code\":400,\"description\":\"message can't be deleted\"}"};

static void there_answer(ctest_t *test, const e2e_answer_spec *answer) {
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), answer), EVSTEP_DONE);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
}

static void there_send(ctest_t *test, uint16_t flags) {
    approval_kit_open(test, THERE_BOT, flags);
    approval_kit_schedule(test, THERE_BOT, THERE_SOON);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void there_delete(ctest_t *test, const e2e_answer_spec *answer) {
    there_send(test, THERE_BOTH);
    approval_kit_answer(test, THERE_FIRST);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    if (answer->status == there_refused.status) there_answer(test, answer);
}

static void there_approves_a_second_text(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, approval_kit_approve(test));
}

static void there_write_anew(ctest_t *test, uint32_t calls) {
    there_approves_a_second_text(test);
    if (calls == 2u) there_answer(test, &there_lost);
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void there_send_the_new_text(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 60), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    approval_kit_answer(test, THERE_SECOND);
}

static const publications_record *there_pub(uint32_t revision) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    (void)publications_key(approval_kit_post()->post_id, revision, THERE_BOT, pub_id);
    return publications_by_id(posting_bench_pubs(approval_kit_bench()), pub_id);
}

static bool there_resolve(ctest_t *test, uint32_t revision, const char *more) {
    static char args[160];
    char hex[THERE_ID + 1];
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(hex + index * 2u, 3u, "%02x", (unsigned)there_pub(revision)->pub_id[index]);
    }
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void there_settles(ctest_t *test, const there_call *call) {
    CHECK_EQ_U64(test, there_resolve(test, call->revision, call->more) ? 1u : 0u, call->is_taken);
    CHECK(test, approval_kit_says(call->said));
}

static void there_shows(ctest_t *test, uint16_t tool, const char *said) {
    const char *args = tool == POSTING_TOOL_WHERE ? THERE_EVENT : "{}";
    CHECK(test, tool == POSTING_TOOL_SHOW ? approval_kit_post_tool(test, tool, "") : approval_kit_tool(test, tool, args));
    CHECK(test, approval_kit_says(said));
}

static void there_old_one_closes(ctest_t *test, const char *why) {
    static const there_call CALLS[] = {{"", THERE_BESIDE_WAY, 1, 1},
                                       {THERE_IS_ONLINE, "Nothing changed. ", 1, 0},
                                       {THERE_IS_ONLINE, THERE_BESIDE_WAY, 1, 0},
                                       {THERE_SEND_AGAIN, THERE_BESIDE_WAY, 1, 0}};
    there_shows(test, POSTING_TOOL_ALERTS, " action=resolve pub_id=");
    CHECK(test, approval_kit_says("call resolve with outcome not_online; do not call withdraw, it takes down the new text"));
    there_settles(test, &(there_call){"", why, 1, 1});
    for (size_t index = 0; index < sizeof CALLS / sizeof CALLS[0]; index++) there_settles(test, &CALLS[index]);
    there_shows(test, POSTING_TOOL_ALERTS, "alerts: 1 ");
    there_settles(test, &(there_call){THERE_NOT_ONLINE, "the old message is no longer online", 1, 1});
    there_shows(test, POSTING_TOOL_ALERTS, "alerts: 0 ");
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    there_shows(test, POSTING_TOOL_ALERTS, "alerts: 0 ");
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    there_send_the_new_text(test);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_SCHEDULED_STATE);
}

static void there_only_the_new_one_goes(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 4);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "\"message_id\":43"));
}

static void t_there_a_refused_old_one_beside_the_new_text_closes_with_resolve(ctest_t *test) {
    there_delete(test, &there_refused);
    there_write_anew(test, 3u);
    there_old_one_closes(test, "The channel refused to delete this message.");
    there_only_the_new_one_goes(test);
}

static void t_there_a_lost_old_one_beside_the_new_text_closes_with_resolve(ctest_t *test) {
    there_delete(test, &there_lost);
    there_write_anew(test, 2u);
    there_old_one_closes(test, "The channel's answer to the deletion of this message was lost.");
    there_only_the_new_one_goes(test);
}

static void t_there_a_withdrawn_post_names_the_hand_and_resolve(ctest_t *test) {
    static const e2e_answer_spec *const ANSWERS[] = {&there_refused, &there_lost};
    static const there_call CALLS[] = {{THERE_IS_ONLINE, THERE_STAY_WAY, 1, 0}, {"", THERE_STAY_WAY, 1, 1}};
    for (size_t index = 0; index < 2u; index++) {
        there_delete(test, ANSWERS[index]);
        if (index == 1u) there_answer(test, &there_lost);
        for (size_t call = 0; call < sizeof CALLS / sizeof CALLS[0]; call++) {
            there_settles(test, &CALLS[call]);
            there_shows(test, POSTING_TOOL_ALERTS, "alerts: 1 ");
        }
        there_settles(test, &(there_call){THERE_NOT_ONLINE, "the old message is no longer online", 1, 1});
        there_shows(test, POSTING_TOOL_ALERTS, "alerts: 0 ");
        CHECK_EQ_U64(test, approval_kit_calls(), 2);
    }
}

static void t_there_an_approved_text_that_waits_is_spared(ctest_t *test) {
    there_delete(test, &there_refused);
    there_approves_a_second_text(test);
    there_shows(test, POSTING_TOOL_ALERTS, " action=resolve pub_id=");
    there_settles(test, &(there_call){"", THERE_BESIDE_WAY, 1, 1});
    there_settles(test, &(there_call){THERE_NOT_ONLINE, "the old message is no longer online", 1, 1});
    there_shows(test, POSTING_TOOL_ALERTS, "alerts: 0 ");
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void there_live_without_a_number(ctest_t *test, uint16_t flags) {
    there_send(test, flags);
    there_answer(test, &there_lost);
    CHECK(test, there_resolve(test, 1u, THERE_IS_ONLINE));
    CHECK_EQ_U64(test, there_pub(1u)->remote_id_bytes, 0);
}

static void t_there_a_message_without_a_number_is_left_to_the_hand(ctest_t *test) {
    there_live_without_a_number(test, EDITORIAL_CHAN_CAN_DELETE);
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, approval_kit_says("the number of its message is not known") && !approval_kit_says("takes it down"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says(THERE_UNKNOWN));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says(THERE_UNKNOWN));
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    there_shows(test, POSTING_TOOL_ALERTS, "alerts: 1 ");
    CHECK(test, approval_kit_deleted_by_hand(test));
    there_shows(test, POSTING_TOOL_ALERTS, "alerts: 0 ");
    there_approves_a_second_text(test);
}

static void t_there_after_the_start_nothing_is_left_to_do(ctest_t *test) {
    there_send(test, THERE_BOTH);
    there_answer(test, &there_lost);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, THERE_BEGUN_S), EVSTEP_DONE);
    CHECK(test, there_resolve(test, 1u, "") && !approval_kit_says("send_again"));
    there_settles(test, &(there_call){THERE_NOT_ONLINE, "The event has already begun, so there is nothing more to do.", 1, 1});
    CHECK(test, !approval_kit_says("schedule"));
    there_shows(test, POSTING_TOOL_ALERTS, "alerts: 0 ");
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void there_loses_the_change_to_a_new_day(ctest_t *test) {
    there_send(test, THERE_BOTH);
    approval_kit_answer(test, THERE_FIRST);
    approval_kit_event(test, APPROVAL_KIT_START + THERE_MOVE_S, 1);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    there_answer(test, &there_lost);
}

static void t_there_a_change_that_did_not_arrive_leaves_the_post_online(ctest_t *test) {
    there_loses_the_change_to_a_new_day(test);
    there_settles(test, &(there_call){THERE_SEND_AGAIN, "that means only that the change did not arrive", 2, 0});
    there_settles(test, &(there_call){THERE_NOT_ONLINE, "The post still counts as online, with its old text.", 2, 1});
    CHECK_EQ_U64(test, there_pub(1u)->state, EDITORIAL_PUB_LIVE_STATE);
    there_shows(test, POSTING_TOOL_ALERTS, "the old text is still online");
    CHECK(test, !approval_kit_says("by itself"));
    CHECK(test, approval_kit_says(" do=look at it with show, call edit with the new text, then approve "));
    there_shows(test, POSTING_TOOL_SHOW, "\nstate: live with the old version,");
    CHECK(test, approval_kit_says(THERE_OLD_START));
    there_shows(test, POSTING_TOOL_WHERE, " online=the old version,");
    CHECK(test, approval_kit_says(THERE_OLD_START));
    there_approves_a_second_text(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
}

static void t_there_the_time_of_the_looks_is_the_one_of_the_channel(ctest_t *test) {
    uint32_t looks_s = 0;
    for (uint8_t look = 0; look < CHAN_SYNC_CHECKS_MAX; look++) {
        looks_s += chan_sync_backoff_s(CHAN_SYNC_CHECK_BASE_S, CHAN_SYNC_CHECK_CAP_S, look);
    }
    CHECK_EQ_U64(test, looks_s, RESOLVE_WORDS_LOOKS_S);
}

CTEST_SUITE("posting_not_there_system",
            {"a_refused_old_one_beside_the_new_text_closes_with_resolve", t_there_a_refused_old_one_beside_the_new_text_closes_with_resolve},
            {"a_lost_old_one_beside_the_new_text_closes_with_resolve", t_there_a_lost_old_one_beside_the_new_text_closes_with_resolve},
            {"a_withdrawn_post_names_the_hand_and_resolve", t_there_a_withdrawn_post_names_the_hand_and_resolve},
            {"an_approved_text_that_waits_is_spared", t_there_an_approved_text_that_waits_is_spared},
            {"a_message_without_a_number_is_left_to_the_hand", t_there_a_message_without_a_number_is_left_to_the_hand},
            {"after_the_start_nothing_is_left_to_do", t_there_after_the_start_nothing_is_left_to_do},
            {"a_change_that_did_not_arrive_leaves_the_post_online", t_there_a_change_that_did_not_arrive_leaves_the_post_online},
            {"the_time_of_the_looks_is_the_one_of_the_channel", t_there_the_time_of_the_looks_is_the_one_of_the_channel})
