#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum { OFF_PAUSE_S = 500, OFF_TURNS = 400, OFF_LOCAL_S = 7200 };

static const char OFF_WHY[] = "the channel is switched off";
static const char OFF_STEP[] = " action=switch_set channel=1 do=switch publishing on with switch_set: then Simple deletes it by itself";
static const char OFF_SAID[] = "The message is still on the channel, and Simple does not delete it now: the channel is switched off. Delete it"
                               " there by hand, then call resolve with pub_id=";

static void off_switch(ctest_t *test, bool enabled) {
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), 1, enabled), EVSTEP_DONE);
    walk_run();
}

static void off_long_after(void) {
    for (uint32_t turn = 0; turn < 12u; turn++) walk_run();
}

static void off_act(ctest_t *test, const char *letters) {
    for (const char *letter = letters; *letter != '\0'; letter++) CHECK(test, walk_act(test, *letter));
}

static void off_open(ctest_t *test) {
    CHECK(test, walk_play(test, "nl"));
    off_switch(test, false);
}

static void off_lists_say(ctest_t *test, const char *why, const char *step) {
    char words[256];
    (void)snprintf(words, sizeof words, "the message is still online, its deletion waits: %s%s", why, step);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 1 ") && approval_kit_says("reason=the post was withdrawn; the message is still online"));
    CHECK(test, approval_kit_says(why) && approval_kit_says(step));
    CHECK(test, !approval_kit_says("action=resolve"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("waiting: 1\n") && approval_kit_says(words));
}

static void off_lists_are_empty(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 0 "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("waiting: 0\n"));
}

static void off_ends(ctest_t *test, uint32_t calls) {
    off_long_after();
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK_EQ_U64(test, walk_online(), 0u);
    off_lists_are_empty(test);
}

static void off_withdraw(ctest_t *test) {
    CHECK(test, walk_act(test, 'w'));
    CHECK(test, approval_kit_says(OFF_SAID));
    off_lists_say(test, OFF_WHY, OFF_STEP);
}

static void off_resolve_as_named(ctest_t *test) {
    char args[96];
    static const char SUBJECT[] = "alert kind=pub_attention subject=";
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    const char *named = strstr(approval_kit_reply(), SUBJECT);
    CHECK(test, named != NULL);
    if (named == NULL) return;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%.32s\",\"outcome\":\"not_online\"}", named + strlen(SUBJECT));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
}

static void off_busy(ctest_t *test) {
    const e2e_answer_spec busy = {.status = 429, .exchanged = 1,
                                  .body = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":500}}"};
    CHECK_EQ_I64(test, walk_answer_to(walk_now()->call.go_seq, &busy), EVSTEP_DONE);
    walk_now()->call.is_open = 0;
    walk_read_log();
}

static void t_a_withdrawn_message_stays_named_until_the_channel_runs(ctest_t *test) {
    off_open(test);
    off_withdraw(test);
    off_long_after();
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    off_lists_say(test, OFF_WHY, OFF_STEP);
    off_switch(test, true);
    off_act(test, "l");
    off_ends(test, 2u);
}

static void t_deleted_by_hand_and_told_ends_with_one_call(ctest_t *test) {
    off_open(test);
    off_withdraw(test);
    walk_delete_by_hand(WALK_FIRST_NUMBER);
    off_resolve_as_named(test);
    off_lists_are_empty(test);
    off_switch(test, true);
    off_act(test, "l");
    off_ends(test, 2u);
}

static void t_deleted_by_hand_and_not_told_makes_one_call(ctest_t *test) {
    off_open(test);
    off_withdraw(test);
    walk_delete_by_hand(WALK_FIRST_NUMBER);
    off_switch(test, true);
    off_act(test, "l");
    off_ends(test, 2u);
}

static void t_a_wrong_answer_does_not_leave_the_message_online(ctest_t *test) {
    off_open(test);
    off_withdraw(test);
    off_resolve_as_named(test);
    off_lists_are_empty(test);
    CHECK_EQ_U64(test, walk_online(), 1u);
    off_switch(test, true);
    off_act(test, "l");
    off_ends(test, 2u);
}

static void off_names_the_old_message(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("reason=the post was withdrawn; the message is still online") && approval_kit_says(OFF_STEP));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("the message is still online, its deletion waits") && approval_kit_says(OFF_STEP));
    CHECK(test, !approval_kit_says("the old message is deleted first"));
}

static void t_a_new_text_does_not_hide_the_old_message(ctest_t *test) {
    off_open(test);
    off_withdraw(test);
    off_act(test, "e");
    off_names_the_old_message(test);
    off_act(test, "a");
    off_names_the_old_message(test);
    CHECK(test, approval_kit_says("state=approved") && approval_kit_says(OFF_STEP));
    CHECK(test, !approval_kit_says("do=nothing"));
    off_resolve_as_named(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, !approval_kit_says("the message is still online"));
}

static void t_a_refused_deletion_is_not_promised_while_off(ctest_t *test) {
    CHECK(test, walk_play(test, "nlwf"));
    off_switch(test, false);
    off_act(test, "w");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 1 ") && approval_kit_says(OFF_STEP));
    CHECK(test, !approval_kit_says("the channel is asked once more"));
    off_resolve_as_named(test);
    off_lists_are_empty(test);
}

static void t_a_correction_of_a_deleted_message_is_no_second_post(ctest_t *test) {
    off_open(test);
    off_act(test, "ea");
    walk_delete_by_hand(WALK_FIRST_NUMBER);
    off_switch(test, true);
    off_act(test, "l");
    off_long_after();
    CHECK_EQ_U64(test, approval_kit_calls(), 2u);
    CHECK_EQ_U64(test, walk_online(), 0u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 1 ") && approval_kit_says(" action=resolve pub_id="));
}

static void t_a_message_deleted_by_hand_ends_with_its_withdrawal(ctest_t *test) {
    off_open(test);
    walk_delete_by_hand(WALK_FIRST_NUMBER);
    off_switch(test, true);
    off_long_after();
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    off_act(test, "wcl");
    off_ends(test, 2u);
}

static void t_a_pause_of_the_channel_is_told(ctest_t *test) {
    CHECK(test, walk_play(test, "nlwc"));
    off_busy(test);
    off_lists_say(test, "the channel asked for a pause", " action=none do=nothing: Simple deletes it by itself after the pause");
    CHECK(test, walk_act(test, 'w'));
    CHECK(test, approval_kit_says("the channel asked for a pause. It deletes it by itself after the pause."));
    off_long_after();
    off_act(test, "l");
    off_ends(test, 3u);
}

static void t_a_paused_correction_is_told(ctest_t *test) {
    CHECK(test, walk_play(test, "nleac"));
    off_busy(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("waiting: 1\n") && approval_kit_says("the channel asked for a pause"));
    off_long_after();
    off_act(test, "l");
    CHECK_EQ_U64(test, approval_kit_calls(), 3u);
    off_lists_are_empty(test);
}

static void off_sheet_says(ctest_t *test, int64_t ends_utc) {
    static const char AT_ONCE[] = "after approve: the change goes out by itself at once\n";
    const int64_t local = ends_utc + OFF_LOCAL_S;
    char words[256];
    (void)snprintf(words, sizeof words, "after approve: the change goes out by itself when the pause that this channel asked for is over,"
                   " at the earliest on Friday, 15 January 2027 at %02u:%02u\n", (unsigned)(local / 3600 % 24), (unsigned)(local / 60 % 60));
    CHECK(test, strstr(walk_now()->shown, ends_utc == 0 ? AT_ONCE : words) != NULL);
}

static void t_the_sheet_of_a_change_names_the_end_of_a_pause(ctest_t *test) {
    int64_t ends_utc;
    CHECK(test, walk_play(test, "nleac"));
    off_busy(test);
    ends_utc = walk_clock() + OFF_PAUSE_S;
    off_act(test, "ev");
    off_sheet_says(test, ends_utc);
    off_act(test, "b");
    for (uint32_t turn = 0; turn < OFF_TURNS && approval_kit_calls() == 2u; turn++) walk_pass(1u);
    CHECK_EQ_U64(test, approval_kit_calls(), 3u);
    CHECK(test, walk_clock() >= ends_utc && walk_clock() < ends_utc + 60);
    off_act(test, "lev");
    off_sheet_says(test, 0);
}

static void t_a_pause_that_begins_after_the_look_ends_the_sheet(ctest_t *test) {
    CHECK(test, walk_play(test, "nleac"));
    off_act(test, "ev");
    off_sheet_says(test, 0);
    off_busy(test);
    CHECK(test, !walk_act(test, 'b') && approval_kit_says("content hash does not match"));
    off_act(test, "vb");
}

static void t_a_deletion_on_its_way_ends(ctest_t *test) {
    CHECK(test, walk_play(test, "nlwc"));
    off_switch(test, false);
    off_lists_are_empty(test);
    off_act(test, "l");
    off_ends(test, 2u);
}

CTEST_SUITE("posting_off_system",
            {"a_withdrawn_message_stays_named_until_it_runs", t_a_withdrawn_message_stays_named_until_the_channel_runs},
            {"deleted_by_hand_and_told_ends_with_one_call", t_deleted_by_hand_and_told_ends_with_one_call},
            {"deleted_by_hand_and_not_told_makes_one_call", t_deleted_by_hand_and_not_told_makes_one_call},
            {"a_wrong_answer_leaves_no_message_online", t_a_wrong_answer_does_not_leave_the_message_online},
            {"a_new_text_does_not_hide_the_old_message", t_a_new_text_does_not_hide_the_old_message},
            {"a_refused_deletion_is_not_promised_while_off", t_a_refused_deletion_is_not_promised_while_off},
            {"a_correction_of_a_deleted_message_is_no_post", t_a_correction_of_a_deleted_message_is_no_second_post},
            {"a_message_deleted_by_hand_ends_with_its_withdrawal", t_a_message_deleted_by_hand_ends_with_its_withdrawal},
            {"a_pause_of_the_channel_is_told", t_a_pause_of_the_channel_is_told},
            {"a_paused_correction_is_told", t_a_paused_correction_is_told},
            {"the_sheet_of_a_change_names_the_end_of_a_pause", t_the_sheet_of_a_change_names_the_end_of_a_pause},
            {"a_pause_after_the_look_ends_the_sheet", t_a_pause_that_begins_after_the_look_ends_the_sheet},
            {"a_deletion_on_its_way_ends", t_a_deletion_on_its_way_ends})
