#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

static void walk_says_all(ctest_t *test, const char *const *parts, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK(test, approval_kit_says(parts[index]));
}

static void walk_the_arrived_message_ends_the_approval(ctest_t *test, const char *story) {
    static const char *const SHOWN[] = {"state: stale\n", "Or approve this new text: then the post is wanted again"};
    static const char *const WAITS[] = {" state=stale ", " action=approve "};
    CHECK(test, walk_play(test, story));
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    walk_says_all(test, SHOWN, sizeof SHOWN / sizeof SHOWN[0]);
    CHECK(test, !approval_kit_says("this approval was given to change"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    walk_says_all(test, WAITS, sizeof WAITS / sizeof WAITS[0]);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("remove it by hand"));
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

static void t_walk_only_an_approval_takes_a_withdrawal_back(ctest_t *test) {
    static const char *const STORIES[] = {"lDwe",  "nlDwe",    "lDwer",    "leacDwe", "leacDwel", "lealDwe", "lDwea", "leacDwea", "lealDwea",
                                          "lDweae", "cwel",    "cweal",    "cweDl",   "ncwel",    "leacwel", "hleacwle", "leackel", "lwDe",
                                          "cweDal", "ncweDal", "cweDala"};
    static const char *const ARRIVED[] = {"cweDal", "ncweDal", "WNBcweDal"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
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

static bool walk_shows(ctest_t *test, const char *story, const char *words) {
    return walk_play(test, story) && walk_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says(words);
}

static void t_walk_a_cancelled_event_is_no_withdrawal_by_a_person(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "lDke"));
    CHECK(test, walk_shows(test, "lDk", "stays online as it is. Changed since then: the event was cancelled."));
    CHECK(test, !approval_kit_says("this post was withdrawn"));
    CHECK(test, walk_shows(test, "lDke", "online: the event was cancelled, and the message of this post"));
    CHECK(test, !approval_kit_says("this post was withdrawn"));
    CHECK(test, walk_shows(test, "lDwe", "online: this post was withdrawn and its message is still online."));
}

static void t_walk_a_cancelled_event_leaves_a_way_out(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "lDk"));
    CHECK(test, !walk_act(test, 'w') && walk_online() == 1u);
    CHECK(test, approval_kit_says("Delete the message there by hand, then call resolve with pub_id="));
}

CTEST_SUITE("posting_walk_withdrawn",
            {"a_cancelled_event_leaves_a_way_out", t_walk_a_cancelled_event_leaves_a_way_out},
            {"a_new_text_goes_out_after_the_deletion", t_walk_a_new_text_goes_out_after_the_deletion},
            {"a_cancelled_event_is_no_withdrawal_by_a_person", t_walk_a_cancelled_event_is_no_withdrawal_by_a_person},
            {"only_an_approval_takes_a_withdrawal_back", t_walk_only_an_approval_takes_a_withdrawal_back},
            {"a_false_answer_does_not_take_a_withdrawal_back", t_walk_a_false_answer_does_not_take_a_withdrawal_back})
