#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

static void event_story_is_clean(ctest_t *test, const char *story) {
    const walk_verdict *seen = walk_judge(test, story);
    for (uint32_t index = 0; index < seen->count; index++) {
        (void)fprintf(stderr, "history %s breaks rule %u: %s\n", story, (unsigned)seen->found[index].rule, seen->found[index].words);
    }
    CHECK_EQ_U64(test, seen->count, 0);
    CHECK(test, seen->is_played != 0);
}

static void t_a_text_by_hand_is_asked_about_when_its_event_changes(ctest_t *test) {
    static const char *const STORIES[] = {"hlR", "hlm", "hleR", "hlRHP", "hcOml", "lwfRe", "lwfme"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) event_story_is_clean(test, STORIES[index]);
}

static void t_an_approved_post_stopped_by_its_event_is_told(ctest_t *test) {
    static const char *const STORIES[] = {"ZHP", "WHP", "ZHPHP", "ZHPB", "WHPN", "ZmHP", "ZHPea"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) event_story_is_clean(test, STORIES[index]);
}

static void t_an_approved_post_of_a_completed_event_is_told(ctest_t *test) {
    static const char *const STORIES[] = {"ZEP", "WEP", "ZEPB", "ZEB"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) event_story_is_clean(test, STORIES[index]);
}

static void t_a_completed_event_leaves_what_may_be_online(ctest_t *test) {
    static const char *const STORIES[] = {"yE", "cEl", "cEy"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) event_story_is_clean(test, STORIES[index]);
}

CTEST_SUITE("posting_walk_event_system",
            {"an_approved_post_stopped_by_its_event_is_told", t_an_approved_post_stopped_by_its_event_is_told},
            {"an_approved_post_of_a_completed_event_is_told", t_an_approved_post_of_a_completed_event_is_told},
            {"a_completed_event_leaves_what_may_be_online", t_a_completed_event_leaves_what_may_be_online},
            {"a_text_by_hand_is_asked_about_when_its_event_changes", t_a_text_by_hand_is_asked_about_when_its_event_changes})
