#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

typedef struct older_report {
    editorial_pub_live_report fact;
    char number[2];
} older_report;

static uint32_t older_sends(void) {
    const walk_world *world = walk_now();
    return world->message_count + (world->call.is_open != 0 && world->call.method == WALK_SEND ? 1u : 0u);
}

static void older_holds_the_new_text(ctest_t *test, const char *story) {
    uint32_t sends;
    CHECK(test, walk_play(test, story));
    sends = older_sends();
    CHECK(test, !walk_act(test, 'p'));
    walk_run();
    CHECK_EQ_U64(test, older_sends(), sends);
    (void)walk_act(test, 'N');
    (void)walk_act(test, 'B');
    walk_run();
    CHECK_EQ_U64(test, older_sends(), sends);
}

static void older_hold_the_new_text(ctest_t *test, const char *const *stories, size_t count) {
    for (size_t index = 0; index < count; index++) older_holds_the_new_text(test, stories[index]);
}

static void older_goes_out_once(ctest_t *test) {
    const uint32_t messages = walk_now()->message_count;
    CHECK_EQ_U64(test, walk_online(), 0);
    CHECK(test, walk_act(test, 'p') && walk_act(test, 'l'));
    walk_settle(test);
    CHECK_EQ_U64(test, walk_now()->message_count, messages + 1u);
    CHECK_EQ_U64(test, walk_online(), 1);
}

static bool older_id_is_taken(ctest_t *test, const char *text) {
    static const char STEP[] = " action=resolve pub_id=";
    const char *row = strstr(text, STEP);
    char args[96];
    if (row == NULL) return false;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%.32s\",\"outcome\":\"not_online\"}", row + strlen(STEP));
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static bool older_word_is_taken(ctest_t *test) {
    return older_id_is_taken(test, approval_kit_reply());
}

static void older_is_deleted_by_hand(ctest_t *test) {
    walk_settle(test);
    CHECK(test, !walk_act(test, 'p'));
    for (uint32_t index = 0; index < walk_now()->message_count; index++) walk_now()->messages[index].is_online = 0;
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && older_word_is_taken(test));
}

static void t_older_while_its_deletion_is_under_way(ctest_t *test) {
    static const char *const STORIES[] = {"lwea", "nlwea", "cwea", "ncwea"};
    older_hold_the_new_text(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_older_after_a_refused_deletion(ctest_t *test) {
    static const char *const STORIES[] = {"lwfea", "nlwfea", "3lwfea", "4lwfea", "lwDea", "nlwDea", "4lwDea", "4nlwDea",
                                          "lwDwea", "nlwDwea", "leacwDwea", "leacwDwerea", "4lwDwea", "4leacwDwea"};
    older_hold_the_new_text(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_older_after_a_second_withdrawal_both_lists_name_one_step(ctest_t *test) {
    static const char *const STORIES[] = {"lwDwea", "nlwDwea", "leacwDwea", "4leacwDwea"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_settle(test);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says(" action=schedule "));
        CHECK(test, approval_kit_says(" action=resolve pub_id="));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(" action=resolve pub_id="));
        CHECK(test, older_word_is_taken(test));
    }
}

static void t_older_while_nobody_knows_whether_it_is_gone(ctest_t *test) {
    static const char *const STORIES[] = {"lweax", "lweay", "nlweax", "nlweay", "cweax", "cweay", "ncweax", "ncweay"};
    older_hold_the_new_text(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_older_that_lies_in_another_place(ctest_t *test) {
    static const char *const STORIES[] = {"lVwea", "nlVwea", "ldwea", "nldwea", "lVwerea", "nlVwerea"};
    older_hold_the_new_text(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_older_after_the_destination_came_back(ctest_t *test) {
    static const char *const STORIES[] = {"lVweaV", "nlVweaV", "ldwUea", "nldwUea", "nlVweVa", "nlVwVea", "lVweaVea", "ldwUeaea"};
    older_hold_the_new_text(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_older_that_the_channel_can_no_longer_change(ctest_t *test) {
    static const char *const STORIES[] = {"lCDwea", "nlCDwea", "lDCwea", "nlDCwea", "cwDeal", "ncwDeal"};
    older_hold_the_new_text(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_older_after_a_change_of_the_event(ctest_t *test) {
    static const char *const STORIES[] = {"lwDeaR", "lwDeam", "lwDeaH", "lwDeaHP", "lwDeak", "lVkeV", "lVweam", "ldwUeaS"};
    older_hold_the_new_text(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_older_when_the_week_is_planned(ctest_t *test) {
    static const char *const STORIES[] = {"WplVwea", "WNplVwea", "WNplwfea", "WplwDea", "WplVweaN", "WNBlVwea", "QplVwea", "QplVweaN"};
    older_hold_the_new_text(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_older_a_cancelled_event_leaves_a_way_out(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "lDk"));
    CHECK(test, !walk_act(test, 'w') && walk_online() == 1u);
    CHECK(test, approval_kit_says("Delete the message there by hand, then call resolve with pub_id="));
}

static void t_older_the_text_goes_out_once_simple_deleted_the_older_message(ctest_t *test) {
    static const char *const STORIES[] = {"lwea", "nlwea", "cwea", "ncwea"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_settle(test);
        older_goes_out_once(test);
    }
}

static void t_older_the_text_goes_out_once_a_person_deleted_the_older_message(ctest_t *test) {
    static const char *const STORIES[] = {"lwfea", "nlwfea", "lwDea", "nlwDea", "lVwea", "nlVwea", "ldwUea", "nldwUea"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        older_is_deleted_by_hand(test);
        older_goes_out_once(test);
    }
}

static void t_older_the_text_goes_out_once_a_lost_deletion_is_settled(ctest_t *test) {
    static const char *const STORIES[] = {"lweax", "lweay", "nlweax", "nlweay"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        older_is_deleted_by_hand(test);
        older_goes_out_once(test);
    }
}

static const char *older_alert_row(ctest_t *test) {
    static const char ROW[] = "kind=pub_attention ";
    const char *row = NULL;
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    row = strstr(approval_kit_reply(), ROW);
    CHECK(test, row != NULL);
    return row == NULL ? "" : row;
}

static void older_row_says(ctest_t *test, const char *step) {
    static const char WHY[] = "severity=person reason=Simple has changed nothing: the old post is still online, so the new text was not sent ";
    const char *row = older_alert_row(test);
    const char *end = strchr(row, '\n');
    const char *why = strstr(row, WHY);
    const char *what = strstr(row, step);
    CHECK(test, end != NULL && why != NULL && why < end);
    CHECK(test, what != NULL && what < end);
}

static void t_older_a_plan_beside_the_old_message_is_refused(ctest_t *test) {
    static const char *const STORIES[] = {"lVweapl", "nlVweapl", "ldwUeapl", "nldwUeapl"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, !walk_play(test, STORIES[index]));
        CHECK(test, approval_kit_says("Not planned: ") && approval_kit_says("it is not certain yet that it is gone, so the new text is not sent."));
        CHECK_EQ_U64(test, walk_online(), 1);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
    }
}

static void t_older_when_a_planned_week_comes_due(ctest_t *test) {
    static const char *const STORIES[] = {"WpldwUeaNB", "WplVwVeaNB", "WNBcwea", "WpldwUeaB", "QpldwUeaNB", "QplVwVeaNB", "QplVwVeaB"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        older_holds_the_new_text(test, STORIES[index]);
        CHECK_EQ_U64(test, older_sends(), 1);
    }
}

static void t_older_the_week_says_why_the_text_was_not_sent(ctest_t *test) {
    static const char *const STORIES[] = {"WpldwUeaNB", "WplVwVeaNB", "QpldwUeaNB", "QplVwVeaNB"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_run();
        older_row_says(test, " action=resolve pub_id=");
        approval_kit_restart(test);
        older_row_says(test, " action=resolve pub_id=");
        CHECK(test, older_word_is_taken(test));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" state=approved ") && approval_kit_says(" action=schedule "));
        CHECK(test, walk_act(test, 'w'));
        CHECK_EQ_U64(test, older_sends(), 1);
    }
}

static uint32_t older_plans_without_the_tool(ctest_t *test) {
    const uint32_t planned = approval_kit_count(EDITORIAL_POST_SCHEDULED);
    editorial_schedule_wanted plan = {.due_utc = walk_clock() + 600, .revision = 2, .channel = walk_now()->channel, .actor = EDITORIAL_ORIGIN_PERSON};
    memcpy(plan.post_id, approval_kit_post()->post_id, sizeof plan.post_id);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_SCHEDULE_WANTED, &plan, sizeof plan), EVSTEP_DONE);
    return approval_kit_count(EDITORIAL_POST_SCHEDULED) - planned;
}

static void t_older_a_plan_that_goes_past_the_tool_is_refused_too(ctest_t *test) {
    CHECK(test, walk_play(test, "nlwea"));
    CHECK_EQ_U64(test, older_plans_without_the_tool(test), 0);
    CHECK(test, walk_act(test, 'l'));
    CHECK_EQ_U64(test, older_plans_without_the_tool(test), 1);
}

static void t_older_a_text_beside_it_is_not_held_for_the_week(ctest_t *test) {
    static const char *const STORIES[] = {"Qple", "Wple", "Qplea", "Wplea"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        (void)walk_act(test, 'N');
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
        CHECK(test, !approval_kit_says(" state=held "));
    }
}

static void t_older_the_week_goes_on_beside_a_deletion_by_hand(ctest_t *test) {
    static const char *const STORIES[] = {"QplwfeN", "QplwexN", "QplVweN", "QpldweN", "WplVweN"};
    static const char DRAFT[] = " state=draft ";
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        const char *row = NULL;
        CHECK(test, walk_play(test, STORIES[index]));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
        row = strstr(approval_kit_reply(), DRAFT);
        CHECK(test, !approval_kit_says(" state=held "));
        CHECK(test, row != NULL && older_id_is_taken(test, row));
    }
}

static void t_older_a_second_withdrawal_leaves_the_row(ctest_t *test) {
    static const char *const STORIES[] = {"ncwealx", "nlweax", "nlwx", "ncwlx"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        CHECK_EQ_U64(test, walk_act(test, 'w'), index < 2u);
        CHECK(test, approval_kit_says("Simple has deleted nothing with this call") && approval_kit_says("then call resolve with pub_id="));
        walk_settle(test);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
        CHECK(test, approval_kit_says(" action=resolve pub_id=") && older_word_is_taken(test));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says(" action=resolve "));
    }
}

static void t_older_beside_a_stale_text_is_not_withdrawn_again(ctest_t *test) {
    CHECK(test, walk_play(test, "lweamx"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says(" action=resolve pub_id=") && !approval_kit_says(" action=withdraw"));
    CHECK(test, approval_kit_says("until then it counts as online") && !approval_kit_says("takes down the new text"));
}

static void t_older_when_a_planned_post_comes_due(ctest_t *test) {
    static const char *const STORIES[] = {"ZplVwea", "ZpldwUea", "ZplwDea", "Zplwfea", "ZplVwVea"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]) && walk_act(test, 'B'));
        walk_run();
        CHECK_EQ_U64(test, older_sends(), 1);
        older_is_deleted_by_hand(test);
        older_goes_out_once(test);
    }
}

static void older_is_found_again(ctest_t *test) {
    older_report report = {.fact = {.live_utc = walk_clock(), .remote_id_bytes = sizeof report.number, .confirmed = 1u, .channel = walk_now()->channel,
                                    .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .sender = EDITORIAL_PUB_ACTOR_SYSTEM},
                           .number = {'4', '2'}};
    const uint32_t bytes = (uint32_t)(offsetof(older_report, number) + sizeof report.number);
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        CHECK_EQ_I64(test, sscanf(walk_now()->call.pub_id + 2u * index, "%2hhx", &report.fact.pub_id[index]), 1);
    }
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_PUB_LIVE_REPORT, &report, bytes), EVSTEP_DONE);
}

static void older_ends_with_a_deletion_by_hand(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("the old post is still online, so the new text was not sent") && approval_kit_says(" action=resolve pub_id="));
    older_is_deleted_by_hand(test);
    CHECK_EQ_U64(test, walk_online(), 0);
}

static void t_older_when_the_old_message_is_found_again_after_the_plan(ctest_t *test) {
    static const char *const STORIES[] = {"ldwUe", "nldwUe"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && older_word_is_taken(test));
        CHECK(test, walk_act(test, 'a') && walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"2027-01-15 11:20\""));
        CHECK(test, walk_act(test, 'C'));
        older_is_found_again(test);
        walk_pass(5400);
        CHECK_EQ_U64(test, older_sends(), 1);
        older_ends_with_a_deletion_by_hand(test);
    }
}

static bool older_said_gone(ctest_t *test) {
    static const char FIRST[] = "\npub ";
    char args[96];
    const char *line;
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    line = strstr(approval_kit_reply(), FIRST);
    CHECK(test, line != NULL && strstr(line, " rev=1 ") != NULL);
    if (line == NULL) return false;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%.32s\",\"outcome\":\"not_online\"}", line + strlen(FIRST));
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void t_older_is_not_closed_while_its_change_is_open(ctest_t *test) {
    static const char *const STORIES[][2] = {{"lRapcCD", "x"}, {"lRapcCD", "f"}, {"lRapcxCD", ""}, {"lRapcfCD", ""}, {"lRapcxV", ""}, {"lRapcfV", ""}};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index][0]));
        CHECK(test, !older_said_gone(test));
        CHECK(test, STORIES[index][1][0] == '\0' || walk_act(test, STORIES[index][1][0]));
        walk_settle(test);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alert kind="));
        CHECK(test, approval_kit_says(" action="));
    }
}

static void t_older_is_closed_while_no_change_was_handed_over(ctest_t *test) {
    static const char *const STORIES[] = {"lRCD", "lRCDa", "leCDa"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]) && older_said_gone(test));
    }
}

CTEST_SUITE("posting_no_new_text_beside_an_older_message",
            {"is_not_closed_while_its_change_is_open", t_older_is_not_closed_while_its_change_is_open},
            {"is_closed_while_no_change_was_handed_over", t_older_is_closed_while_no_change_was_handed_over},
            {"while_its_deletion_is_under_way", t_older_while_its_deletion_is_under_way},
            {"after_a_refused_deletion", t_older_after_a_refused_deletion},
            {"after_a_second_withdrawal_both_lists_name_one_step", t_older_after_a_second_withdrawal_both_lists_name_one_step},
            {"while_nobody_knows_whether_it_is_gone", t_older_while_nobody_knows_whether_it_is_gone},
            {"that_lies_in_another_place", t_older_that_lies_in_another_place},
            {"after_the_destination_came_back", t_older_after_the_destination_came_back},
            {"that_the_channel_can_no_longer_change", t_older_that_the_channel_can_no_longer_change},
            {"after_a_change_of_the_event", t_older_after_a_change_of_the_event},
            {"when_the_week_is_planned", t_older_when_the_week_is_planned},
            {"a_plan_beside_the_old_message_is_refused", t_older_a_plan_beside_the_old_message_is_refused},
            {"when_a_planned_week_comes_due", t_older_when_a_planned_week_comes_due},
            {"the_week_says_why_the_text_was_not_sent", t_older_the_week_says_why_the_text_was_not_sent},
            {"a_plan_that_goes_past_the_tool_is_refused_too", t_older_a_plan_that_goes_past_the_tool_is_refused_too},
            {"a_text_beside_it_is_not_held_for_the_week", t_older_a_text_beside_it_is_not_held_for_the_week},
            {"the_week_goes_on_beside_a_deletion_by_hand", t_older_the_week_goes_on_beside_a_deletion_by_hand},
            {"a_second_withdrawal_leaves_the_row", t_older_a_second_withdrawal_leaves_the_row},
            {"beside_a_stale_text_is_not_withdrawn_again", t_older_beside_a_stale_text_is_not_withdrawn_again},
            {"when_a_planned_post_comes_due", t_older_when_a_planned_post_comes_due},
            {"when_the_old_message_is_found_again_after_the_plan", t_older_when_the_old_message_is_found_again_after_the_plan},
            {"a_cancelled_event_leaves_a_way_out", t_older_a_cancelled_event_leaves_a_way_out},
            {"the_text_goes_out_once_simple_deleted_the_older_message", t_older_the_text_goes_out_once_simple_deleted_the_older_message},
            {"the_text_goes_out_once_a_person_deleted_the_older_message", t_older_the_text_goes_out_once_a_person_deleted_the_older_message},
            {"the_text_goes_out_once_a_lost_deletion_is_settled", t_older_the_text_goes_out_once_a_lost_deletion_is_settled})
