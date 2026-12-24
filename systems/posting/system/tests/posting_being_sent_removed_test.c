#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

enum { REMOVED_FIRST = 1, REMOVED_NEW = 2 };

static const char REMOVED_NOW[] = "it is being sent right now";
static const char *const REMOVED_SENDS[] = {"leCDa", "nleCDa", "lRCDa", "lwDea", "nlwDea", "lwfea", "nlwfea"};
static const char *const REMOVED_CHANGES[] = {"leac", "nleac", "lRapc", "leacCD", "lRapcCD"};

enum { REMOVED_SEND_COUNT = sizeof REMOVED_SENDS / sizeof REMOVED_SENDS[0], REMOVED_CHANGE_COUNT = sizeof REMOVED_CHANGES / sizeof REMOVED_CHANGES[0] };

static uint32_t removed_sends(void) {
    const walk_world *world = walk_now();
    return world->message_count + (world->call.is_open != 0 && world->call.method == WALK_SEND ? 1u : 0u);
}

static bool removed_tool_says(ctest_t *test, uint16_t tool, const char *words) {
    return approval_kit_tool(test, tool, "{}") && approval_kit_says(words);
}

static bool removed_word_on(ctest_t *test, unsigned revision) {
    char label[16];
    char args[96];
    const char *line;
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    (void)snprintf(label, sizeof label, " rev=%u ", revision);
    line = strstr(approval_kit_reply(), "\npub ");
    while (line != NULL && strncmp(line + 37, label, strlen(label)) != 0) line = strstr(line + 1, "\npub ");
    CHECK(test, line != NULL);
    if (line == NULL) return false;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%.32s\",\"outcome\":\"not_online\"}", line + 5);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void removed_by_hand(void) {
    for (uint32_t index = 0; index < walk_now()->message_count; index++) walk_delete_by_hand(walk_now()->messages[index].number);
}

static void removed_new_text_is_out(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story));
    walk_settle(test);
    removed_by_hand();
    CHECK(test, removed_word_on(test, REMOVED_FIRST));
    CHECK(test, walk_act(test, 'p') && walk_act(test, 'c'));
    CHECK_EQ_U64(test, walk_now()->call.method, WALK_SEND);
    CHECK_EQ_U64(test, walk_online(), 0);
}

static void removed_ends_with(ctest_t *test, uint32_t online, uint32_t sends) {
    walk_settle(test);
    walk_pass(5400u);
    walk_settle(test);
    CHECK_EQ_U64(test, walk_online(), online);
    CHECK_EQ_U64(test, removed_sends(), sends);
}

static void t_no_word_about_a_message_sends_the_new_text_again(ctest_t *test) {
    for (size_t index = 0; index < REMOVED_SEND_COUNT; index++) {
        removed_new_text_is_out(test, REMOVED_SENDS[index]);
        CHECK(test, !removed_word_on(test, REMOVED_FIRST));
        CHECK(test, !removed_word_on(test, REMOVED_NEW));
        CHECK(test, removed_tool_says(test, POSTING_TOOL_WAITING, "waiting: 0\n"));
        CHECK(test, removed_tool_says(test, POSTING_TOOL_ALERTS, "alerts: 0 "));
        CHECK(test, !walk_act(test, 'a') && !walk_act(test, 'p'));
        removed_ends_with(test, 1u, 2u);
        CHECK(test, removed_tool_says(test, POSTING_TOOL_WAITING, "waiting: 0\n"));
        CHECK(test, removed_tool_says(test, POSTING_TOOL_ALERTS, "alerts: 0 "));
    }
}

static void removed_zone_changes(ctest_t *test) {
    const editorial_rule_zone_set zone = {.std_offset_s = 10800, .dst_offset_s = 10800};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
    walk_pass(1u);
}

static void t_a_text_edited_meanwhile_waits_for_the_answer(ctest_t *test) {
    for (size_t index = 0; index < REMOVED_SEND_COUNT; index++) {
        removed_new_text_is_out(test, REMOVED_SENDS[index]);
        removed_zone_changes(test);
        CHECK(test, walk_act(test, 'e'));
        CHECK(test, removed_tool_says(test, POSTING_TOOL_WAITING, REMOVED_NOW) && !approval_kit_says(" action=approve "));
        CHECK(test, !removed_word_on(test, REMOVED_FIRST));
        CHECK(test, !walk_act(test, 'a') && approval_kit_says(REMOVED_NOW));
        removed_ends_with(test, 1u, 2u);
        CHECK(test, removed_tool_says(test, POSTING_TOOL_WAITING, "waiting: 1\n"));
    }
}

static void removed_new_message_is_settled(ctest_t *test) {
    CHECK(test, removed_tool_says(test, POSTING_TOOL_ALERTS, " action=resolve pub_id="));
    removed_by_hand();
    CHECK(test, removed_word_on(test, REMOVED_NEW));
}

static void t_a_withdrawal_keeps_its_row_until_the_new_message_is_gone(ctest_t *test) {
    for (size_t index = 0; index < REMOVED_SEND_COUNT; index++) {
        const bool can_delete = strchr(REMOVED_SENDS[index], 'D') == NULL;
        removed_new_text_is_out(test, REMOVED_SENDS[index]);
        CHECK(test, walk_act(test, 'w') && approval_kit_says(REMOVED_NOW));
        CHECK(test, walk_act(test, 'l'));
        removed_ends_with(test, can_delete ? 0u : 1u, 2u);
        if (!can_delete) removed_new_message_is_settled(test);
        CHECK(test, removed_tool_says(test, POSTING_TOOL_ALERTS, "alerts: 0 "));
        CHECK(test, removed_tool_says(test, POSTING_TOOL_WAITING, "waiting: 0\n"));
    }
}

static void t_a_lost_answer_asks_and_sends_nothing(ctest_t *test) {
    for (size_t index = 0; index < 2u * REMOVED_SEND_COUNT; index++) {
        const bool was_done = index % 2u != 0;
        removed_new_text_is_out(test, REMOVED_SENDS[index / 2u]);
        CHECK(test, walk_act(test, was_done ? 'y' : 'x'));
        CHECK(test, !removed_word_on(test, REMOVED_FIRST));
        CHECK(test, removed_tool_says(test, POSTING_TOOL_WAITING, " action=resolve "));
        removed_ends_with(test, was_done ? 1u : 0u, was_done ? 2u : 1u);
        CHECK(test, removed_tool_says(test, POSTING_TOOL_WAITING, " action=resolve "));
    }
}

static void removed_during_its_change(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story));
    CHECK_EQ_U64(test, walk_now()->call.method, WALK_EDIT);
    removed_by_hand();
    CHECK(test, !removed_word_on(test, REMOVED_FIRST));
    CHECK(test, !removed_word_on(test, REMOVED_NEW));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says(" action=approve "));
}

static const char *removed_step_after(const char *story, char answer) {
    const bool is_out_of_reach = strstr(story, "CD") != NULL;
    return is_out_of_reach && answer == 'f' ? " action=show post_id=" : " action=resolve pub_id=";
}

static void t_a_message_removed_during_its_change_is_not_sent_anew_by_itself(ctest_t *test) {
    static const char ANSWERS[] = {'f', 'x'};
    for (size_t index = 0; index < 2u * REMOVED_CHANGE_COUNT; index++) {
        const char *story = REMOVED_CHANGES[index / 2u];
        const char answer = ANSWERS[index % 2u];
        removed_during_its_change(test, story);
        CHECK(test, walk_act(test, answer));
        removed_ends_with(test, 0u, 1u);
        CHECK(test, removed_tool_says(test, POSTING_TOOL_ALERTS, removed_step_after(story, answer)));
    }
}

static void t_a_message_removed_during_its_change_can_be_withdrawn(ctest_t *test) {
    for (size_t index = 0; index < REMOVED_CHANGE_COUNT; index++) {
        removed_during_its_change(test, REMOVED_CHANGES[index]);
        CHECK(test, walk_act(test, 'w'));
        CHECK(test, walk_act(test, 'f'));
        removed_ends_with(test, 0u, 1u);
        CHECK(test, removed_tool_says(test, POSTING_TOOL_WAITING, "waiting: 0\n"));
    }
}

CTEST_SUITE("posting_being_sent_removed",
            {"no_word_about_a_message_sends_the_new_text_again", t_no_word_about_a_message_sends_the_new_text_again},
            {"a_text_edited_meanwhile_waits_for_the_answer", t_a_text_edited_meanwhile_waits_for_the_answer},
            {"a_withdrawal_keeps_its_row_until_the_new_message_is_gone", t_a_withdrawal_keeps_its_row_until_the_new_message_is_gone},
            {"a_lost_answer_asks_and_sends_nothing", t_a_lost_answer_asks_and_sends_nothing},
            {"a_message_removed_during_its_change_is_not_sent_anew_by_itself", t_a_message_removed_during_its_change_is_not_sent_anew_by_itself},
            {"a_message_removed_during_its_change_can_be_withdrawn", t_a_message_removed_during_its_change_can_be_withdrawn})
