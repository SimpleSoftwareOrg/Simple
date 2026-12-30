#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

static void walk_says_all(ctest_t *test, const char *const *parts, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK(test, approval_kit_says(parts[index]));
}

static void walk_the_arrived_message_ends_the_approval(ctest_t *test, const char *story) {
    static const char *const SHOWN[] = {"state: stale\n", "Or approve this new text: then the post is wanted again"};
    static const char *const WAITS[] = {" state=stale ", " action=approve "};
    static const char *const ALERTS[] = {" action=approve ", "then approve it: it replaces the old text there; or"};
    CHECK(test, walk_play(test, story));
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    walk_says_all(test, SHOWN, sizeof SHOWN / sizeof SHOWN[0]);
    CHECK(test, !approval_kit_says("this approval was given to change"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    walk_says_all(test, WAITS, sizeof WAITS / sizeof WAITS[0]);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    walk_says_all(test, ALERTS, sizeof ALERTS / sizeof ALERTS[0]);
    CHECK(test, !walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, approval_kit_says("an older message of this post turned out to be online") && approval_kit_says("then approve it again for"));
}

static void walk_a_new_approval_changes_the_message(ctest_t *test) {
    const uint32_t calls = approval_kit_calls();
    CHECK(test, walk_act(test, 'a'));
    CHECK(test, walk_act(test, 'l'));
    CHECK_EQ_U64(test, walk_online(), 1);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("was withdrawn and is wanted again"));
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
}

static void walk_are_clean(ctest_t *test, const char *const *stories, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK(test, walk_is_clean(test, stories[index]));
}

static void t_walk_only_an_approval_takes_a_withdrawal_back(ctest_t *test) {
    static const char *const STORIES[] = {"cwel", "cweal", "cweDl", "ncwel", "leacwel", "hleacwle", "leackel"};
    walk_are_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_walk_a_draft_keeps_a_withdrawal_that_cannot_delete(ctest_t *test) {
    static const char *const STORIES[] = {"lDwe", "nlDwe", "lDwer", "leacDwe", "leacDwel", "lealDwe", "lwDe"};
    walk_are_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_walk_an_approval_ends_a_withdrawal_that_cannot_delete(ctest_t *test) {
    static const char *const STORIES[] = {"lDwea", "leacDwea", "lealDwea", "lDweae"};
    walk_are_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_walk_a_message_that_arrives_late_asks_for_an_approval(ctest_t *test) {
    static const char *const STORIES[] = {"cweDal", "ncweDal", "cweDala"};
    static const char *const ARRIVED[] = {"cweDal", "ncweDal", "WNBcweDal"};
    walk_are_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
    for (size_t index = 0; index < sizeof ARRIVED / sizeof ARRIVED[0]; index++) {
        walk_the_arrived_message_ends_the_approval(test, ARRIVED[index]);
        walk_a_new_approval_changes_the_message(test);
    }
}

static void withdrawn_answer(ctest_t *test, const char *story, const char *outcome) {
    static const char SUBJECT[] = "subject=";
    char args[96];
    const char *row = NULL;
    CHECK(test, walk_play(test, story) && approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    row = strstr(approval_kit_reply(), "alert kind=pub_");
    row = row == NULL ? NULL : strstr(row, SUBJECT);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%.32s\",\"outcome\":\"%s\"}", row + strlen(SUBJECT), outcome);
    (void)approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
    walk_run();
}

static void t_walk_a_false_answer_does_not_take_a_withdrawal_back(ctest_t *test) {
    static const char *const STORIES[][2] = {{"lDwe", "online"},  {"cwx", "online"},  {"cwex", "online"},
                                             {"cweDx", "online"}, {"cwey", "online"}, {"ncwex", "online"}};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        withdrawn_answer(test, STORIES[index][0], STORIES[index][1]);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("old post remains live; remove it by hand"));
        CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("stays online as it is"));
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
    }
}

static void t_walk_a_wanted_post_is_not_to_be_removed(ctest_t *test) {
    static const char *const STORIES[] = {"leafd", "leacfd", "lealed", "nleafd", "nlealed", "lVwea", "nlVwea"};
    walk_are_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_walk_a_changed_event_leaves_an_approved_post_wanted(ctest_t *test) {
    static const char *const STORIES[] = {"lVweaR", "lVweam", "lVweaH", "lVweaHP", "lVweaRe", "lVweaRer"};
    walk_are_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static bool walk_alerts_say(ctest_t *test, const char *story, const char *words) {
    return walk_play(test, story) && approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(words);
}

static bool walk_shows(ctest_t *test, const char *story, const char *words) {
    return walk_play(test, story) && walk_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(words);
}

static bool walk_waiting_says(ctest_t *test, const char *words) {
    return approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(words);
}

static void walk_the_lists_ask_for_the_deletion(ctest_t *test, const char *story) {
    static const char STEP[] = " do=delete the old message there by hand, then call resolve with outcome not_online; do not call withdraw";
    CHECK(test, walk_alerts_say(test, story, "reason=Simple has changed nothing: the old post is still online, so the new text was not sent"));
    CHECK(test, approval_kit_says(STEP) && !approval_kit_says("old post remains live"));
    CHECK(test, walk_waiting_says(test, " action=resolve pub_id=") && approval_kit_says(STEP));
    CHECK(test, !walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
}

static void walk_the_old_one_goes_and_no_new_text_comes(ctest_t *test, const char *story) {
    static const char STEP[] = " do=delete it there by hand, then call resolve with outcome not_online; until then it counts as online";
    CHECK(test, walk_alerts_say(test, story, "reason=Simple has changed nothing: the old post is still online, so the new text was not sent"));
    CHECK(test, approval_kit_says(" action=resolve pub_id=") && approval_kit_says(STEP) && !approval_kit_says("old post remains live"));
    CHECK(test, walk_waiting_says(test, " action=resolve pub_id=") && approval_kit_says(STEP));
    CHECK(test, !walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
}

static bool walk_a_new_text_waits(ctest_t *test, const char *story) {
    walk_the_lists_ask_for_the_deletion(test, story);
    return approval_kit_says("it is not certain yet that it is gone, so the new text is not sent.");
}

static void t_walk_a_text_approved_after_a_withdrawal_stays_wanted(ctest_t *test) {
    static const char *const WAITS[] = {"lVwea", "nlVwea", "lVweaV", "nlVweaV"};
    static const char *const OTHERS[] = {"lVwead", "nlVwead", "ldweaU"};
    for (size_t index = 0; index < sizeof WAITS / sizeof WAITS[0]; index++) CHECK(test, walk_a_new_text_waits(test, WAITS[index]));
    for (size_t index = 0; index < sizeof OTHERS / sizeof OTHERS[0]; index++) walk_the_lists_ask_for_the_deletion(test, OTHERS[index]);
    walk_the_lists_ask_for_the_deletion(test, "cweDalCa");
}

static void t_walk_a_changed_event_leaves_the_text_wanted(ctest_t *test) {
    static const char *const STORIES[] = {"lVweaR", "lVweam", "lVweaH", "lVweaHP", "lVweaRe"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) walk_the_old_one_goes_and_no_new_text_comes(test, STORIES[index]);
}

static void t_walk_a_cancelled_event_offers_no_new_post(ctest_t *test) {
    static const char *const STORIES[] = {"lVke", "lVkeV", "lVkeVe", "lVkeRV", "ldkeU", "lVze", "lVzeV"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_alerts_say(test, STORIES[index], " by hand"));
        CHECK(test, approval_kit_says(" action=resolve pub_id="));
        CHECK(test, !approval_kit_says("then approve it"));
        CHECK(test, !approval_kit_says("approve and schedule it"));
        CHECK(test, !approval_kit_says("replaces the old text by itself"));
        CHECK(test, !walk_act(test, 'a') && approval_kit_calls() == 1u);
    }
}

static void walk_the_approved_text_is_for_a_new_post(ctest_t *test, const char *story) {
    walk_the_lists_ask_for_the_deletion(test, story);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("delete it there by hand, then call resolve as `alerts` says."));
    CHECK(test, approval_kit_says("place: is not sent until it is certain that the old post is gone"));
    CHECK(test, !approval_kit_says("changes the post that is live"));
    CHECK(test, !approval_kit_says("is wanted again"));
    CHECK_EQ_U64(test, walk_online(), 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_walk_an_approval_does_only_what_its_sheet_said(ctest_t *test) {
    static const char *const STORIES[] = {"ldwUea", "ldwUead", "ldwUeaV", "ldwUeaVD"};
    CHECK(test, walk_shows(test, "ldwUe", "place: is not sent until it is certain that the old post is gone"));
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) walk_the_approved_text_is_for_a_new_post(test, STORIES[index]);
}

static void walk_one_message_stays_and_the_lists_say_how_to_end_it(ctest_t *test, const char *story) {
    CHECK(test, walk_is_clean(test, story) && walk_play(test, story));
    walk_settle(test);
    for (uint32_t round = 0; round < 2u; round++) {
        CHECK(test, !walk_act(test, 'p'));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(" action=resolve pub_id="));
        CHECK(test, walk_waiting_says(test, " action=resolve pub_id="));
        CHECK_EQ_U64(test, walk_online(), 1);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
        (void)walk_act(test, 'l');
    }
}

static void t_walk_no_second_post_beside_the_old_one(ctest_t *test) {
    static const char *const STORIES[] = {"ldwUea", "ldwUeaS", "ldwUeaea", "lVweaVea", "nlVweVa", "nlVwVea", "nldwUea", "nlVwVeaS", "nlVweVwea"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++)
        walk_one_message_stays_and_the_lists_say_how_to_end_it(test, STORIES[index]);
}

static void t_walk_no_second_post_after_a_refused_deletion(ctest_t *test) {
    static const char *const STORIES[] = {"4lwDea", "4lwDeaR", "4lwDeam", "4lwDeaHP", "4lwDeae", "4nlwDea", "4nlwDeae"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++)
        walk_one_message_stays_and_the_lists_say_how_to_end_it(test, STORIES[index]);
}

static void t_walk_a_second_withdrawal_after_a_new_text_closes_nothing(ctest_t *test) {
    static const char *const STORIES[] = {"nlVwea", "nldwea", "nlwDea", "lVwea", "lwDea"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]) && walk_act(test, 'w'));
        walk_settle(test);
        CHECK(test, !walk_act(test, 'w') && approval_kit_says("then call resolve with pub_id=") && walk_online() == 1u);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(" action=resolve pub_id="));
    }
}

static void t_walk_a_withdrawn_post_is_to_go_until_an_approval(ctest_t *test) {
    static const char *const STORIES[] = {"lVwe", "lVweR", "lVwer", "lVweRe", "lVweaw", "lVweaRw", "lVweak", "nlVwe", "lDke"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_alerts_say(test, STORIES[index], " by hand"));
        CHECK(test, !approval_kit_says("Simple has changed nothing"));
    }
}

static void t_walk_a_message_that_is_to_be_changed_is_not_to_be_removed(ctest_t *test) {
    static const char *const STORIES[] = {"cweDala", "cweDalal", "ncweDala", "WNBcweDala", "cweDalaf", "cweDalam", "cweDalaH", "cweDalae"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_alerts_say(test, STORIES[index], "alerts: "));
        CHECK(test, !approval_kit_says("old post remains live"));
        CHECK(test, !approval_kit_says("Simple has changed nothing"));
    }
}

static void walk_waits_for_days_and_goes_out_once(ctest_t *test, uint32_t calls) {
    enum { WALK_DAY = 86400, WALK_DAYS = 8 };
    for (uint32_t day = 0; day < WALK_DAYS; day++) {
        CHECK(test, walk_waiting_says(test, "waiting: 1\n") && approval_kit_says(" action=schedule "));
        walk_pass(WALK_DAY);
    }
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, walk_act(test, 'p') && walk_act(test, 'l'));
    walk_run();
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
    CHECK_EQ_U64(test, walk_online(), 1);
    CHECK(test, walk_waiting_says(test, "waiting: 0\n"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0"));
}

static void t_walk_a_text_without_an_event_waits_until_it_is_planned(ctest_t *test) {
    CHECK(test, walk_play(test, "ncwea") && walk_act(test, 'l'));
    CHECK(test, !walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, walk_act(test, 'l') && walk_online() == 0);
    walk_waits_for_days_and_goes_out_once(test, 2);
    CHECK(test, walk_a_new_text_waits(test, "nlVwea"));
    withdrawn_answer(test, "nlVwea", "not_online");
    CHECK(test, approval_kit_says("Nothing is sent. The approved new text has no time yet: call schedule to send it."));
    walk_world *world = walk_now();
    world->messages[0].is_online = 0;
    walk_waits_for_days_and_goes_out_once(test, 1);
}

static void walk_a_late_text_has_a_row_until_the_end(ctest_t *test) {
    walk_settle(test);
    CHECK(test, walk_waiting_says(test, "waiting: 1\n"));
    CHECK(test, approval_kit_says(" reason=not sent: the event has begun action=none do=nothing, this row ends with the event"));
    CHECK(test, !walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, walk_act(test, 'O') && walk_waiting_says(test, "waiting: 0\n"));
}

static void t_walk_a_text_that_can_no_longer_go_out_has_a_row(ctest_t *test) {
    static const char *const STORIES[] = {"weaT", "lweaT", "lweaRT", "lweamT", "lweaHPT", "4lweaT"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_is_clean(test, STORIES[index]) && walk_play(test, STORIES[index]));
        walk_a_late_text_has_a_row_until_the_end(test);
    }
    CHECK(test, walk_is_clean(test, "weapT") && walk_play(test, "weapT") && walk_waiting_says(test, "waiting: 0\n"));
}

static void t_walk_a_text_held_back_until_the_event_has_a_row(ctest_t *test) {
    static const char *const STORIES[] = {"lVweaT", "lVweaRT", "ldweamT", "lwfeaRT", "3lwDeaRT", "3lwDeaHPT"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_is_clean(test, STORIES[index]));
        withdrawn_answer(test, STORIES[index], "not_online");
        CHECK(test, approval_kit_says("Noted, on your word") && !approval_kit_says("call schedule"));
        walk_a_late_text_has_a_row_until_the_end(test);
    }
}

static void t_walk_an_old_message_beside_a_new_one_is_closed_alone(ctest_t *test) {
    CHECK(test, walk_a_new_text_waits(test, "lVwea"));
    withdrawn_answer(test, "lVwea", "not_online");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0"));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, walk_act(test, 'p') && walk_act(test, 'l'));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0"));
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("state: live"));
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_walk_a_new_text_goes_out_after_the_deletion(ctest_t *test) {
    uint32_t calls;
    CHECK(test, walk_play(test, "cweal") && walk_online() == 1u);
    calls = approval_kit_calls();
    CHECK(test, !walk_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, approval_kit_says("it is not certain yet that it is gone, so the new text is not sent."));
    CHECK(test, walk_act(test, 'l') && walk_online() == 0);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
    CHECK(test, walk_act(test, 'p') && walk_act(test, 'l'));
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 2u);
    CHECK_EQ_U64(test, walk_online(), 1);
}

static void t_walk_a_cancelled_event_is_no_withdrawal_by_a_person(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "lDke"));
    CHECK(test, walk_shows(test, "lDk", "stays online as it is. Changed since then: the event was cancelled."));
    CHECK(test, !approval_kit_says("this post was withdrawn"));
    CHECK(test, walk_shows(test, "lDke", "online: the event was cancelled, and the message of this post"));
    CHECK(test, !approval_kit_says("this post was withdrawn"));
    CHECK(test, walk_shows(test, "lDwe", "online: this post was withdrawn and its message is still online."));
    CHECK(test, walk_shows(test, "lDkeal", "online: this post was to be taken down and is wanted again since"));
}

static void walk_asks_to_delete_only_the_old_message(ctest_t *test) {
    const walk_world *world = walk_now();
    CHECK(test, world->call.is_open != 0 && world->call.method == WALK_DELETE);
    CHECK_EQ_U64(test, world->call.number, WALK_FIRST_NUMBER);
    CHECK_EQ_U64(test, world->messages[0].place, WALK_PLACE_USUAL);
    CHECK_EQ_U64(test, world->place, WALK_PLACE_USUAL);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "\"chat_id\":\"-1009998887776\",\"message_id\":42}"));
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "\"message_id\":43"));
}

static void t_walk_a_withdrawal_deletes_what_it_can_delete_by_now(ctest_t *test) {
    static const struct { const char *story; uint32_t online; } CASES[] = {{"lVweaVw", 0}, {"nlVweaVw", 0}, {"ldweaUw", 0}, {"lVweaVk", 0}, {"leacIwealAw", 0}};
    for (size_t index = 0; index < sizeof CASES / sizeof CASES[0]; index++) {
        uint32_t calls = 0;
        CHECK(test, walk_is_clean(test, CASES[index].story));
        CHECK(test, walk_play(test, CASES[index].story));
        walk_run();
        walk_asks_to_delete_only_the_old_message(test);
        calls = approval_kit_calls();
        CHECK(test, walk_act(test, 'l'));
        (void)walk_act(test, 'w');
        walk_run();
        CHECK_EQ_U64(test, approval_kit_calls(), calls);
        CHECK_EQ_U64(test, walk_online(), CASES[index].online);
    }
}

static void t_walk_a_withdrawal_leaves_the_rest_to_the_person(ctest_t *test) {
    static const char *const STORIES[] = {"lVweVw", "lVweaw", "lVweak", "nlVweaw", "lVweaweVw", "nlVweaweVw", "lIweaweAw"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_run();
        CHECK(test, walk_now()->messages[0].is_online != 0);
        CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "\"message_id\":42}"));
    }
}

static void walk_ends_after_one_deletion(ctest_t *test, uint32_t calls) {
    walk_run();
    walk_run();
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("\nstate: withdrawn\n") && approval_kit_says(" rev=1 ch=1 state=withdrawn"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
    CHECK_EQ_U64(test, walk_online(), 0);
}

static void t_walk_a_restart_asks_no_second_deletion(ctest_t *test) {
    static const char *const STORIES[] = {"nlVweaVSw", "nlVweaVwS", "nlVweaVSwS", "lVweaVSw", "lVweaVwS", "lVweaVSwS"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_is_clean(test, STORIES[index]));
        CHECK(test, walk_play(test, STORIES[index]));
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
        walk_run();
        walk_asks_to_delete_only_the_old_message(test);
        CHECK(test, walk_act(test, 'l'));
        walk_ends_after_one_deletion(test, 2);
    }
}

static void walk_says_it_is_gone(ctest_t *test) {
    static const char STEP[] = " call resolve with pub_id=";
    const char *step = strstr(approval_kit_reply(), STEP);
    char args[96];
    CHECK(test, step != NULL);
    if (step == NULL) return;
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%.32s\",\"outcome\":\"not_online\"}", step + strlen(STEP));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
}

static void t_walk_a_restart_during_the_deletion_asks_no_second_one(ctest_t *test) {
    static const char *const STORIES[] = {"nlVweaVw", "lVweaVw"};
    for (size_t index = 0; index < 2u; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_run();
        walk_asks_to_delete_only_the_old_message(test);
        CHECK(test, walk_act(test, 'Y'));
        walk_run();
        CHECK_EQ_U64(test, approval_kit_calls(), 2);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("answer to a deletion was lost"));
        CHECK(test, !walk_act(test, 'w'));
        walk_says_it_is_gone(test);
        walk_ends_after_one_deletion(test, 2);
    }
}

static void t_walk_the_sheet_names_no_refused_call(ctest_t *test) {
    static const char *const STORIES[] = {"lDk", "lDz", "lVk", "lVz"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_shows(test, STORIES[index], "If it should not stay online, delete it there by hand, then call resolve as `alerts` says."));
        CHECK(test, !approval_kit_says("call withdraw"));
        CHECK(test, !walk_act(test, 'w') && approval_kit_says("then call resolve with pub_id="));
        withdrawn_answer(test, STORIES[index], "not_online");
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0"));
    }
}

static void t_walk_a_changed_destination_leaves_a_way_out(ctest_t *test) {
    static const char *const STORIES[] = {"nlVw",   "lVw",    "lVk",    "lVz",   "leaVk", "leaVz",  "leadk",  "leadz",  "lVwek",
                                          "lVwez",  "lVweak", "lVweaz", "lVweV", "nlVweV", "lVweaV", "nlVweaV"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static void t_walk_a_second_withdrawal_closes_nothing(ctest_t *test) {
    CHECK(test, walk_alerts_say(test, "nlVw", "still online, to be deleted there by hand: this channel has another destination since it went out"));
    CHECK(test, approval_kit_says("do=delete it there by hand, then call resolve with outcome not_online; until then it counts as online"));
    CHECK(test, !walk_act(test, 'w') && approval_kit_says("Delete it there by hand, then call resolve with pub_id="));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1"));
    CHECK_EQ_U64(test, walk_online(), 1);
    withdrawn_answer(test, "nlVw", "not_online");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0"));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

CTEST_SUITE("posting_walk_withdrawn",
            {"a_second_withdrawal_closes_nothing", t_walk_a_second_withdrawal_closes_nothing},
            {"the_sheet_names_no_refused_call", t_walk_the_sheet_names_no_refused_call},
            {"a_changed_destination_leaves_a_way_out", t_walk_a_changed_destination_leaves_a_way_out},
            {"a_new_text_goes_out_after_the_deletion", t_walk_a_new_text_goes_out_after_the_deletion},
            {"an_old_message_beside_a_new_one_is_closed_alone", t_walk_an_old_message_beside_a_new_one_is_closed_alone},
            {"a_text_held_back_until_the_event_has_a_row", t_walk_a_text_held_back_until_the_event_has_a_row},
            {"a_text_that_can_no_longer_go_out_has_a_row", t_walk_a_text_that_can_no_longer_go_out_has_a_row},
            {"a_text_without_an_event_waits_until_it_is_planned", t_walk_a_text_without_an_event_waits_until_it_is_planned},
            {"no_second_post_beside_the_old_one", t_walk_no_second_post_beside_the_old_one},
            {"no_second_post_after_a_refused_deletion", t_walk_no_second_post_after_a_refused_deletion},
            {"a_second_withdrawal_after_a_new_text_closes_nothing", t_walk_a_second_withdrawal_after_a_new_text_closes_nothing},
            {"a_changed_event_leaves_the_text_wanted", t_walk_a_changed_event_leaves_the_text_wanted},
            {"a_text_approved_after_a_withdrawal_stays_wanted", t_walk_a_text_approved_after_a_withdrawal_stays_wanted},
            {"a_cancelled_event_offers_no_new_post", t_walk_a_cancelled_event_offers_no_new_post},
            {"an_approval_does_only_what_its_sheet_said", t_walk_an_approval_does_only_what_its_sheet_said},
            {"a_withdrawn_post_is_to_go_until_an_approval", t_walk_a_withdrawn_post_is_to_go_until_an_approval},
            {"a_message_that_is_to_be_changed_is_not_to_be_removed", t_walk_a_message_that_is_to_be_changed_is_not_to_be_removed},
            {"a_wanted_post_is_not_to_be_removed", t_walk_a_wanted_post_is_not_to_be_removed},
            {"a_changed_event_leaves_an_approved_post_wanted", t_walk_a_changed_event_leaves_an_approved_post_wanted},
            {"a_cancelled_event_is_no_withdrawal_by_a_person", t_walk_a_cancelled_event_is_no_withdrawal_by_a_person},
            {"only_an_approval_takes_a_withdrawal_back", t_walk_only_an_approval_takes_a_withdrawal_back},
            {"a_draft_keeps_a_withdrawal_that_cannot_delete", t_walk_a_draft_keeps_a_withdrawal_that_cannot_delete},
            {"an_approval_ends_a_withdrawal_that_cannot_delete", t_walk_an_approval_ends_a_withdrawal_that_cannot_delete},
            {"a_message_that_arrives_late_asks_for_an_approval", t_walk_a_message_that_arrives_late_asks_for_an_approval},
            {"a_withdrawal_deletes_what_it_can_delete_by_now", t_walk_a_withdrawal_deletes_what_it_can_delete_by_now},
            {"a_withdrawal_leaves_the_rest_to_the_person", t_walk_a_withdrawal_leaves_the_rest_to_the_person},
            {"a_restart_asks_no_second_deletion", t_walk_a_restart_asks_no_second_deletion},
            {"a_restart_during_the_deletion_asks_no_second_one", t_walk_a_restart_during_the_deletion_asks_no_second_one},
            {"a_false_answer_does_not_take_a_withdrawal_back", t_walk_a_false_answer_does_not_take_a_withdrawal_back})
