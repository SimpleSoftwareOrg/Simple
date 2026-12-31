#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static void follow_one(ctest_t *test, const char *story, uint32_t delay_s) {
    const uint32_t before = advice_stats_get()->histories;
    advice_check_history(test, story, delay_s, ADVICE_SETUP_PLAIN);
    CHECK(test, advice_stats_get()->histories == before + 1u);
}

static void stories_only_count(ctest_t *test, const advice_context *context, uint8_t kind, const char *detail) {
    (void)test;
    (void)context;
    (void)kind;
    (void)detail;
}

static const advice_report_ops stories_only_count_ops = {.report = stories_only_count};

static void play_stories(ctest_t *test, const char *const *stories, size_t count,
                         const char *case_name) {
    advice_stats_reset();
    for (size_t index = 0u; index < count; index++) {
        follow_one(test, stories[index], 0u);
        follow_one(test, stories[index], 5u);
    }
    CHECK(test, advice_stats_get()->ways > 0u);
    advice_case_done(test, ADVICE_PROGRAM_STORIES, case_name);
}

static void follow_stories(ctest_t *test, const char *const *stories, size_t count,
                           const char *case_name) {
    advice_set_reporter(NULL);
    play_stories(test, stories, count, case_name);
}

static void t_a_withdrawn_post_asks_its_event_first(ctest_t *test) {
    static const char *const STORIES[] = {"hk", "hz", "WH", "3Tw", "3Ow", "3cwx", "3xHw"};
    follow_stories(test, STORIES, sizeof STORIES / sizeof STORIES[0], "a_withdrawn_post_asks_its_event_first");
}

static const char NO_SHEET[] = ",\"content_hash\":\"0123456789012345678901234567890123456789012345678901234567890123\"";

static void t_withdraw_is_named_only_while_a_message_is_online(ctest_t *test) {
    static const char *const STORIES[] = {"hk", "hz", "3Tw", "3Ow", "3ck", "3lk", "3lCk", "3lOw", "3lwT", "lz"};
    for (size_t index = 0u; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        CHECK(test, !walk_post_tool(test, POSTING_TOOL_APPROVE, NO_SHEET));
        CHECK(test, approval_kit_says("othing "));
        const bool is_named = approval_kit_says("call withdraw");
        CHECK(test, walk_post_tool(test, POSTING_TOOL_WITHDRAW, "") == is_named);
    }
    advice_case_done(test, ADVICE_PROGRAM_STORIES, "withdraw_is_named_only_while_a_message_is_online");
}

static void t_a_lost_answer_of_a_withdrawn_post_comes_first(ctest_t *test) {
    static const char *const STORIES[] = {"3cwx", "3xCw", "3xHw", "3xk"};
    static const uint16_t TOOLS[] = {POSTING_TOOL_APPROVE, POSTING_TOOL_SCHEDULE};
    for (size_t index = 0u; index < 8u; index++) {
        CHECK(test, walk_play(test, STORIES[index / 2u]));
        CHECK(test, !walk_post_tool(test, TOOLS[index % 2u], index % 2u == 0u ? NO_SHEET : ""));
        CHECK(test, approval_kit_says("this post may already be online"));
        CHECK(test, !approval_kit_says("call edit"));
    }
    advice_case_done(test, ADVICE_PROGRAM_STORIES, "a_lost_answer_of_a_withdrawn_post_comes_first");
}

static void t_the_same_on_a_channel_that_is_off(ctest_t *test) {
    static const char *const STORIES[] = {"hsk", "hsz", "WHs"};
    follow_stories(test, STORIES, sizeof STORIES / sizeof STORIES[0], "the_same_on_a_channel_that_is_off");
}

static void t_an_answer_that_is_lost_or_not_there_yet(ctest_t *test) {
    static const char *const STORIES[] = {"3x", "4x", "3xs", "4xs", "4c", "4v", "3lCk"};
    follow_stories(test, STORIES, sizeof STORIES / sizeof STORIES[0], "an_answer_that_is_lost_or_not_there_yet");
}

static void t_a_message_online_when_its_event_has_passed(ctest_t *test) {
    static const char *const STORIES[] = {"leaTR", "leaOm", "lkOf", "lkfO", "lkDO", "lkOx", "lkxO",
                                          "lkO", "lOk", "lOkf", "lOkx", "xOV", "xVO"};
    follow_stories(test, STORIES, sizeof STORIES / sizeof STORIES[0], "a_message_online_when_its_event_has_passed");
}

static void t_what_is_left_beside_a_message_online(ctest_t *test) {
    static const char *const STORIES[] = {"leaOR", "lOkD"};
    advice_set_reporter(&stories_only_count_ops);
    play_stories(test, STORIES, sizeof STORIES / sizeof STORIES[0], "what_is_left_beside_a_message_online");
    advice_set_reporter(NULL);
}

static void t_a_word_forbidden_after_the_yes(ctest_t *test) {
    static const char *const STORIES[] = {"Qq", "Wq"};
    follow_stories(test, STORIES, sizeof STORIES / sizeof STORIES[0], "a_word_forbidden_after_the_yes");
}

CTEST_SUITE("posting_advice_stories",
            {"a_withdrawn_post_asks_its_event_first", t_a_withdrawn_post_asks_its_event_first},
            {"withdraw_is_named_only_while_a_message_is_online", t_withdraw_is_named_only_while_a_message_is_online},
            {"a_lost_answer_of_a_withdrawn_post_comes_first", t_a_lost_answer_of_a_withdrawn_post_comes_first},
            {"the_same_on_a_channel_that_is_off", t_the_same_on_a_channel_that_is_off},
            {"an_answer_that_is_lost_or_not_there_yet", t_an_answer_that_is_lost_or_not_there_yet},
            {"a_message_online_when_its_event_has_passed", t_a_message_online_when_its_event_has_passed},
            {"what_is_left_beside_a_message_online", t_what_is_left_beside_a_message_online},
            {"a_word_forbidden_after_the_yes", t_a_word_forbidden_after_the_yes})
