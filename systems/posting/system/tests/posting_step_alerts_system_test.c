#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

typedef struct step_alert {
    const char *action;
    const char *words;
    const char *never;
    const char *stories;
} step_alert;

static const char TAKES_IT_DOWN[] = "by hand and call withdraw";

static const step_alert STEP_ALERTS[] = {
    {"withdraw", "the channel is asked once more to delete the old message", "do not call withdraw", "lwfeaHPO lwfeaRO lwfeamO lwfeaHPT"},
    {"resolve", "until then it counts as online", "do not call withdraw",
     "lwDeaRT lwdeaRT lwDeaT lwfeaR lwfeaRer 3lwfeaR lwDeaHPT lwfeaHP lwfeHP lwferHP lwfeaHPe lwfeaHPS lwfeaHPD lwfeaHPV lwfeaHPd"},
    {"resolve", "the channel refused to delete it", "the event of a live post changed", "lwfeaHP lwfeHP lwferHP lwfeaR lwfeaHPd"},
    {"resolve", "do not call withdraw", TAKES_IT_DOWN, "leacwDwea leacwVwea leacwdwea nlVwead"},
    {"resolve", "correct the text there by hand", TAKES_IT_DOWN, "leafd nleafd leacfd leafdR leafdm leafV"},
    {"show", "correct it there by hand", TAKES_IT_DOWN, "leVaR leaVR lVRr lVmr"},
    {"reject", "call reject", TAKES_IT_DOWN, "nleV leV nled led lVR lVm lCm nleafeV nleafed"},
    {"show", "publish it there first", "action=approve", "lmH"},
    {"edit", "call edit", "by itself", "leaVTV"},
    {"approve", "an older message of this post is online", "by hand", "cweDal"},
    {"show", "correct it there by hand", TAKES_IT_DOWN, "leCaH"}};

static void step_check_alerts(ctest_t *test, const step_alert *wanted) {
    char action[32];
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    (void)snprintf(action, sizeof action, " action=%s", wanted->action);
    CHECK(test, strstr(approval_kit_reply(), action) != NULL);
    CHECK(test, strstr(approval_kit_reply(), wanted->words) != NULL);
    CHECK(test, strstr(approval_kit_reply(), wanted->never) == NULL);
}

static void step_play_each(ctest_t *test, const step_alert *wanted) {
    char story[WALK_STORY];
    int used = 0;
    for (const char *at = wanted->stories; sscanf(at, "%63s%n", story, &used) == 1; at += used) {
        CHECK(test, walk_play(test, story));
        walk_run();
        step_check_alerts(test, wanted);
    }
}

static void t_step_alerts_name_the_step_of_the_row(ctest_t *test) {
    for (size_t index = 0; index < sizeof STEP_ALERTS / sizeof STEP_ALERTS[0]; index++) step_play_each(test, &STEP_ALERTS[index]);
}

static bool step_reads_the_id(ctest_t *test, char pub_id[WALK_HEX]) {
    static const char STEP[] = " action=resolve pub_id=";
    const char *row = approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") ? strstr(approval_kit_reply(), STEP) : NULL;
    if (row != NULL) (void)snprintf(pub_id, WALK_HEX, "%.32s", row + strlen(STEP));
    return row != NULL;
}

static bool step_word_is_taken(ctest_t *test, const char *pub_id, const char *outcome) {
    char args[96];
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"}", pub_id, outcome);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static void step_corrects_by_hand(ctest_t *test, const char *story) {
    char pub_id[WALK_HEX] = "";
    CHECK(test, walk_play(test, story));
    walk_run();
    CHECK(test, step_reads_the_id(test, pub_id));
    CHECK(test, !step_word_is_taken(test, pub_id, "not_online"));
    CHECK(test, step_word_is_taken(test, pub_id, "online"));
    walk_run();
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, strstr(approval_kit_reply(), pub_id) == NULL);
    CHECK(test, strstr(approval_kit_reply(), "refused to change") == NULL);
}

static void t_step_a_corrected_text_ends_the_refusal(ctest_t *test) {
    static const char *const STORIES[] = {"leafd", "leacfd", "leafV", "leafdR", "leafdm"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) step_corrects_by_hand(test, STORIES[index]);
}

static void t_step_nothing_goes_out_when_the_place_is_back(ctest_t *test) {
    uint32_t version;
    step_corrects_by_hand(test, "leafd");
    version = walk_now()->messages[0].version;
    CHECK(test, walk_act(test, 'U'));
    walk_run();
    CHECK_EQ_U64(test, walk_now()->messages[0].version, version);
    CHECK_EQ_U64(test, walk_now()->message_count, 1);
    CHECK_EQ_U64(test, walk_now()->call.is_open, 0);
}

static void t_step_the_news_of_the_event_stay(ctest_t *test) {
    static const char *const STORIES[] = {"leafdR", "leafdm"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        step_corrects_by_hand(test, STORIES[index]);
        CHECK(test, strstr(approval_kit_reply(), "the event of a live post changed") != NULL);
        CHECK(test, strstr(approval_kit_reply(), "if its text is wrong, correct it there by hand") != NULL);
    }
}

static void t_step_only_the_newest_text_can_be_corrected(ctest_t *test) {
    char pub_id[WALK_HEX] = "";
    CHECK(test, walk_play(test, "leafd"));
    walk_run();
    CHECK(test, step_reads_the_id(test, pub_id) && walk_act(test, 'e'));
    CHECK(test, !step_word_is_taken(test, pub_id, "online"));
}

CTEST_SUITE("posting_step_alerts", {"alerts_name_the_step_of_the_row", t_step_alerts_name_the_step_of_the_row},
            {"a_corrected_text_ends_the_refusal", t_step_a_corrected_text_ends_the_refusal},
            {"nothing_goes_out_when_the_place_is_back", t_step_nothing_goes_out_when_the_place_is_back},
            {"the_news_of_the_event_stay", t_step_the_news_of_the_event_stay},
            {"only_the_newest_text_can_be_corrected", t_step_only_the_newest_text_can_be_corrected})
