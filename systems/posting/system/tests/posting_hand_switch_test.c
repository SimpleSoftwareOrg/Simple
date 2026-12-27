#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    HAND_BOT = 1,
    HAND_CAN_BOTH = 3,
    HAND_NOW = POSTING_BENCH_START_UTC + 50,
    HAND_LATER = POSTING_BENCH_START_UTC + 900,
    HAND_TURNS = 4
};

static const char HAND_SENT[] = "{\"ok\":true,\"result\":{\"message_id\":42}}";
static const char HAND_POST_IT[] = "do=post it there by hand, show has the text and the pictures; then call resolve with outcome \"online\"";
static const char HAND_CORRECT_IT[] = "do=correct the text there by hand, then call resolve with outcome \"online\"";
static const char HAND_NOT_CHANGED[] = "reason=this channel is worked by hand, so Simple did not change this post: the old text is still online";
static const char HAND_DELETE_IT[] = "do=delete it there by hand, then call resolve with outcome not_online";

static void hand_run(ctest_t *test, uint32_t calls) {
    for (uint32_t turn = 0; turn < HAND_TURNS; turn++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void hand_planned(ctest_t *test, int64_t due_utc) {
    approval_kit_open(test, HAND_BOT, HAND_CAN_BOTH);
    approval_kit_schedule(test, HAND_BOT, due_utc);
}

static void hand_live(ctest_t *test) {
    hand_planned(test, HAND_NOW);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, HAND_SENT);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void hand_write_anew(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\""));
}

static bool hand_resolve(ctest_t *test, uint32_t revision, const char *more) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char args[160];
    char hex[33];
    CHECK(test, publications_key(approval_kit_post()->post_id, revision, HAND_BOT, pub_id));
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static bool hand_alert(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(words);
}

static void hand_noted_as_online(ctest_t *test, uint32_t revision, uint32_t calls) {
    CHECK(test, !hand_resolve(test, revision, ",\"outcome\":\"send_again\""));
    CHECK(test, hand_resolve(test, revision, "") && approval_kit_says("by hand"));
    CHECK(test, hand_resolve(test, revision, ",\"outcome\":\"online\""));
    hand_run(test, calls);
    CHECK(test, !hand_alert(test, "resolve") && !approval_kit_says("post_failed") && !approval_kit_says("pub_attention"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("state: live"));
}

static void hand_back(ctest_t *test, uint32_t calls) {
    approval_kit_mode(test, EDITORIAL_MODE_API);
    hand_run(test, calls);
    approval_kit_restart(test);
    hand_run(test, calls);
}

static void t_hand_switch_a_due_post_goes_to_a_person(ctest_t *test) {
    for (uint8_t mode = EDITORIAL_MODE_MANUAL; mode <= EDITORIAL_MODE_DESK; mode++) {
        hand_planned(test, HAND_NOW);
        approval_kit_mode(test, mode);
        hand_run(test, 0);
        CHECK(test, hand_alert(test, HAND_POST_IT) && approval_kit_says("alerts: 2 "));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("do: post it there by hand"));
        hand_noted_as_online(test, 1u, 0);
        hand_back(test, 0);
    }
}

static void t_hand_switch_a_due_post_stays_unsent_after_the_way_back(ctest_t *test) {
    hand_planned(test, HAND_NOW);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    hand_run(test, 0);
    hand_back(test, 0);
    CHECK(test, hand_alert(test, "alert kind=post_failed") && !approval_kit_says("by hand, show has"));
}

static void t_hand_switch_a_planned_post_becomes_a_pack(ctest_t *test) {
    hand_planned(test, HAND_LATER);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    hand_run(test, 0);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK(test, hand_alert(test, "alert kind=manual_pack") && approval_kit_says("action=manual_posted pub_id="));
    hand_back(test, 0);
    CHECK(test, hand_alert(test, "alert kind=manual_pack"));
}

static void t_hand_switch_a_correction_approved_before(ctest_t *test) {
    hand_live(test);
    hand_write_anew(test);
    CHECK(test, approval_kit_approve(test));
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    hand_run(test, 1);
    CHECK(test, hand_alert(test, HAND_NOT_CHANGED) && approval_kit_says(HAND_CORRECT_IT) && approval_kit_says("alerts: 2 "));
    hand_back(test, 1);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    hand_noted_as_online(test, 2u, 1);
}

static void t_hand_switch_a_correction_approved_after(ctest_t *test) {
    hand_live(test);
    hand_write_anew(test);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK(test, approval_kit_approve(test));
    hand_run(test, 1);
    CHECK(test, hand_alert(test, HAND_NOT_CHANGED) && approval_kit_says(HAND_CORRECT_IT) && approval_kit_says("alerts: 2 "));
    hand_noted_as_online(test, 2u, 1);
    hand_back(test, 1);
}

static void hand_still_says_delete_it(ctest_t *test) {
    CHECK(test, hand_alert(test, HAND_DELETE_IT) && !approval_kit_says("refused") && !approval_kit_says("can no longer"));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, hand_alert(test, HAND_DELETE_IT) && !approval_kit_says("refused"));
}

static void t_hand_switch_a_deletion_asked_before(ctest_t *test) {
    hand_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    hand_run(test, 1);
    CHECK(test, hand_alert(test, HAND_DELETE_IT) && approval_kit_says("alerts: 2 "));
    CHECK(test, approval_kit_says("Simple has deleted nothing, delete it there by hand; this channel can no longer delete"));
    hand_back(test, 1);
    hand_still_says_delete_it(test);
    CHECK(test, hand_resolve(test, 1u, ",\"outcome\":\"not_online\""));
    hand_run(test, 1);
    CHECK(test, !hand_alert(test, "pub_attention"));
}

static void t_hand_switch_a_deletion_asked_after(ctest_t *test) {
    hand_live(test);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("Delete the message there by hand"));
    hand_run(test, 1);
    CHECK(test, hand_alert(test, "remove it by hand") && approval_kit_says("alerts: 2 "));
    hand_back(test, 1);
}

static void t_hand_switch_a_retry_does_not_leave(ctest_t *test) {
    const e2e_answer_spec busy = {.status = 429, .exchanged = 1,
                                  .body = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":5}}"};
    hand_planned(test, HAND_NOW);
    approval_kit_run_to_call(test);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &busy), EVSTEP_DONE);
    hand_run(test, 1);
    CHECK(test, hand_alert(test, HAND_POST_IT) && approval_kit_says("alerts: 2 "));
}

static void t_hand_switch_an_unsent_post_can_be_planned_anew(ctest_t *test) {
    hand_planned(test, HAND_NOW);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    hand_run(test, 0);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    hand_write_anew(test);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, approval_kit_says("is ready for a person to post by hand"));
    hand_run(test, 0);
    hand_run(test, 0);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK(test, hand_alert(test, "alert kind=manual_pack") && approval_kit_says("action=manual_posted pub_id="));
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void hand_and_back(ctest_t *test) {
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    approval_kit_mode(test, EDITORIAL_MODE_API);
}

static void t_hand_switch_and_back_at_once_changes_nothing_old(ctest_t *test) {
    hand_live(test);
    hand_write_anew(test);
    CHECK(test, approval_kit_approve(test));
    hand_and_back(test);
    hand_run(test, 1);
    CHECK(test, hand_alert(test, "Simple did not change this post: the old text is still online") && !approval_kit_says("refused"));
    hand_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    hand_and_back(test);
    hand_run(test, 1);
    CHECK(test, hand_alert(test, HAND_DELETE_IT) && !approval_kit_says("refused") && !approval_kit_says("can no longer"));
}

static void t_hand_switch_and_back_before_its_time_the_plan_holds(ctest_t *test) {
    hand_planned(test, HAND_LATER);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 5), EVSTEP_DONE);
    approval_kit_mode(test, EDITORIAL_MODE_API);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static bool hand_shows(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    return approval_kit_says(words);
}

static const char HAND_STAYS[] =
    "nothing goes out: this channel was set to be worked by hand before it left, `alerts` says in a moment what to do";

static void hand_changed_and_back(ctest_t *test) {
    CHECK(test, !hand_shows(test, HAND_STAYS));
    hand_and_back(test);
    CHECK(test, hand_shows(test, HAND_STAYS));
}

static void t_hand_switch_a_due_post_never_promises_to_go(ctest_t *test) {
    hand_planned(test, HAND_NOW);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 5), EVSTEP_DONE);
    hand_changed_and_back(test);
    hand_run(test, 0);
    CHECK(test, !hand_shows(test, HAND_STAYS) && approval_kit_says("not sent: this channel was set to be worked by hand"));
    CHECK(test, hand_alert(test, "alert kind=post_failed"));
}

static void t_hand_switch_a_correction_never_promises_to_go(ctest_t *test) {
    hand_live(test);
    hand_write_anew(test);
    CHECK(test, approval_kit_approve(test));
    hand_changed_and_back(test);
    hand_run(test, 1);
    CHECK(test, !hand_shows(test, HAND_STAYS) && approval_kit_says("call edit with the new text, then approve"));
    CHECK(test, hand_alert(test, "the change did not arrive; the post is online with its old text"));
    hand_write_anew(test);
    CHECK(test, approval_kit_approve(test) && !hand_shows(test, HAND_STAYS));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_hand_switch_a_time_that_came_by_hand_never_promises_to_go(ctest_t *test) {
    hand_planned(test, HAND_LATER);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK(test, !hand_shows(test, HAND_STAYS));
    simclock_advance(&approval_kit_bench()->clock, (uint64_t)(HAND_LATER - POSTING_BENCH_START_UTC) * 1000u);
    approval_kit_mode(test, EDITORIAL_MODE_API);
    CHECK(test, hand_shows(test, HAND_STAYS));
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 5), EVSTEP_DONE);
    hand_run(test, 0);
    CHECK(test, !hand_shows(test, HAND_STAYS));
    CHECK(test, hand_alert(test, "alert kind=post_missed") && approval_kit_says("its time came while the channel was worked by hand"));
}

static void t_hand_switch_a_withdrawn_post_gets_no_such_word(ctest_t *test) {
    hand_planned(test, HAND_NOW);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 5), EVSTEP_DONE);
    hand_and_back(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && !hand_shows(test, HAND_STAYS));
    hand_live(test);
    hand_write_anew(test);
    CHECK(test, approval_kit_approve(test));
    hand_and_back(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && !hand_shows(test, HAND_STAYS));
}

CTEST_SUITE("posting_hand_switch",
            {"a_time_that_came_by_hand_never_promises_to_go", t_hand_switch_a_time_that_came_by_hand_never_promises_to_go},
            {"a_withdrawn_post_gets_no_such_word", t_hand_switch_a_withdrawn_post_gets_no_such_word},
            {"a_due_post_never_promises_to_go", t_hand_switch_a_due_post_never_promises_to_go},
            {"a_correction_never_promises_to_go", t_hand_switch_a_correction_never_promises_to_go},
            {"and_back_before_its_time_the_plan_holds", t_hand_switch_and_back_before_its_time_the_plan_holds},
            {"and_back_at_once_changes_nothing_old", t_hand_switch_and_back_at_once_changes_nothing_old},
            {"an_unsent_post_can_be_planned_anew", t_hand_switch_an_unsent_post_can_be_planned_anew},
            {"a_due_post_goes_to_a_person", t_hand_switch_a_due_post_goes_to_a_person},
            {"a_due_post_stays_unsent_after_the_way_back", t_hand_switch_a_due_post_stays_unsent_after_the_way_back},
            {"a_planned_post_becomes_a_pack", t_hand_switch_a_planned_post_becomes_a_pack},
            {"a_correction_approved_before", t_hand_switch_a_correction_approved_before},
            {"a_correction_approved_after", t_hand_switch_a_correction_approved_after},
            {"a_deletion_asked_before", t_hand_switch_a_deletion_asked_before},
            {"a_deletion_asked_after", t_hand_switch_a_deletion_asked_after},
            {"a_retry_does_not_leave", t_hand_switch_a_retry_does_not_leave})
