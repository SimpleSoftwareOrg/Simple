#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { HELD_PACK_ROUNDS = 40, HELD_PACK_STEP_S = 60 };

typedef struct held_pack_story {
    const char *start;
    const char *changes;
} held_pack_story;

static const held_pack_story HELD_PACK_STORIES[] = {{"QBI", "56789"}, {"QI", "56789"}, {"QNI", "57"}, {"ZI", "mkzH"}, {"WI", "mkzH"}};
static const char HELD_PACK_DO[] = "action=manual_skip"
                                   " do=this post is held, do not post it by hand: call manual_skip, or manual_posted only if it is online already";
static const char HELD_PACK_POST_IT[] = "post it by hand, manual_pack shows it";

static bool held_pack_in(ctest_t *test, uint16_t tool, const char *words) {
    CHECK(test, approval_kit_tool(test, tool, "{}"));
    return approval_kit_says(words);
}

static bool held_pack_opens(ctest_t *test) {
    for (uint32_t round = 0u; round < HELD_PACK_ROUNDS; round++) {
        const int64_t left = walk_goes_out_at() - walk_clock();
        if (held_pack_in(test, POSTING_TOOL_WAITING, HELD_PACK_POST_IT)) return true;
        walk_pass(left > 0 ? posting_kit_seconds(left) : HELD_PACK_STEP_S);
    }
    return false;
}

static void held_pack_is_counted(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    CHECK(test, approval_kit_says("manual_packs count=") && approval_kit_says(" action=manual_skip"));
    CHECK(test, !approval_kit_says("action=manual_posted"));
}

static void held_pack_is_said(ctest_t *test, const char *start) {
    CHECK(test, held_pack_in(test, POSTING_TOOL_WAITING, HELD_PACK_DO));
    CHECK(test, !approval_kit_says(HELD_PACK_POST_IT) && !approval_kit_says("action=manual_posted"));
    CHECK(test, !held_pack_in(test, POSTING_TOOL_ALERTS, "action=manual_posted") && !approval_kit_says(HELD_PACK_POST_IT));
    CHECK(test, start[0] != 'Q' || approval_kit_says("do=this post is held, do not post it by hand"));
    held_pack_is_counted(test);
}

static void held_pack_play(ctest_t *test, const char *start, char change) {
    CHECK(test, walk_play(test, start));
    CHECK(test, held_pack_opens(test));
    CHECK(test, walk_act(test, change));
    walk_pass(5u);
}

static void t_an_open_pack_of_a_held_post_is_not_to_be_posted(ctest_t *test) {
    for (size_t index = 0u; index < sizeof HELD_PACK_STORIES / sizeof HELD_PACK_STORIES[0]; index++) {
        for (const char *change = HELD_PACK_STORIES[index].changes; *change != '\0'; change++) {
            held_pack_play(test, HELD_PACK_STORIES[index].start, *change);
            held_pack_is_said(test, HELD_PACK_STORIES[index].start);
        }
    }
}

static void t_an_open_pack_of_a_post_that_holds_is_to_be_posted(ctest_t *test) {
    CHECK(test, walk_play(test, "QI") && held_pack_opens(test));
    CHECK(test, walk_act(test, '0'));
    walk_pass(5u);
    CHECK(test, held_pack_in(test, POSTING_TOOL_WAITING, HELD_PACK_POST_IT));
    CHECK(test, held_pack_in(test, POSTING_TOOL_ALERTS, "action=manual_posted"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}") && approval_kit_says("action=manual_posted"));
}

static void t_left_out_and_approved_again_a_new_pack_comes(ctest_t *test) {
    held_pack_play(test, "QI", '7');
    CHECK(test, walk_take_named(test, "manual_skip"));
    walk_pass(5u);
    CHECK(test, held_pack_in(test, POSTING_TOOL_WAITING, "action=approve") && !approval_kit_says("manual_skip"));
    CHECK(test, walk_act(test, 'a') && walk_act(test, 'p'));
    CHECK(test, held_pack_opens(test));
    CHECK(test, !approval_kit_says("action=manual_skip"));
    CHECK(test, walk_take_named(test, "manual_posted"));
    CHECK_EQ_U64(test, walk_online(), 1u);
}

static void t_posted_before_the_change_was_seen_can_still_be_said(ctest_t *test) {
    char args[96];
    held_pack_play(test, "QI", '7');
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"url\":\"https://chan.example.test/42\"}", walk_now()->pack);
    CHECK(test, walk_pack_tool(test, ASSIST_MANUAL_ACTION_POSTED, args) != NULL);
    walk_pass(5u);
    CHECK(test, held_pack_in(test, POSTING_TOOL_WAITING, "waiting: ") && !approval_kit_says("manual_skip"));
}

CTEST_SUITE("posting_held_pack",
            {"an_open_pack_of_a_held_post_is_not_to_be_posted", t_an_open_pack_of_a_held_post_is_not_to_be_posted},
            {"an_open_pack_of_a_post_that_holds_is_to_be_posted", t_an_open_pack_of_a_post_that_holds_is_to_be_posted},
            {"left_out_and_approved_again_a_new_pack_comes", t_left_out_and_approved_again_a_new_pack_comes},
            {"posted_before_the_change_was_seen_can_still_be_said", t_posted_before_the_change_was_seen_can_still_be_said})
