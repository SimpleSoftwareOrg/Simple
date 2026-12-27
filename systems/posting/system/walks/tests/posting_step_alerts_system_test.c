#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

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
    {"show", "correct it there by hand", TAKES_IT_DOWN, "leVaR leaVR lVRr lVmr lVmar lVRar"},
    {"show", "this notice stays until the event is over", TAKES_IT_DOWN, "lCDmr lCVmr lCmr lVmrE lCmrE"},
    {"resolve", "then call resolve with outcome \"online\"", TAKES_IT_DOWN, "leafE"},
    {"reject", "call reject", TAKES_IT_DOWN, "nleV leV nled led lVR lVm lCm nleafeV nleafed"},
    {"show", "publish it there first", "action=approve", "lmH"},
    {"edit", "call edit", "by itself", "leaVTV"},
    {"approve", "it replaces the old text there", "can not go out any more", "lmrEe"},
    {"reject", "if its text is wrong, correct it there by hand; then call reject", "schedule", "lCmE lCmT"},
    {"approve", "an older message of this post is online", "not_online", "cweDal"},
    {"show", "correct it there by hand", TAKES_IT_DOWN, "leCaH"},
    {"resolve", "until then it counts as online", "once more", "cweDalvC cweDalvV cweDalvd lVweaVT ldweaUT"},
    {"reject", "if the old text is right, or you correct it there by hand, call reject", "remove it by hand", "lealeCa lealeaC"},
    {"reject", "if its text is wrong, correct it there by hand; then call reject", TAKES_IT_DOWN, "leVareHa leafdHea leaVE lHeaV"},
    {"withdraw", "the event is hidden in the calendar", "this notice stays", "leVarH leaVH lVRrH leVarHO leVarHV"}};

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
    for (const char *next = wanted->stories; sscanf(next, "%63s%n", story, &used) == 1; next += used) {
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
    CHECK(test, strstr(approval_kit_reply(), " action=resolve") == NULL);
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

static void t_step_the_next_text_goes_out_when_the_place_is_back(ctest_t *test) {
    step_corrects_by_hand(test, "leafd");
    CHECK(test, walk_act(test, 'U') && walk_act(test, 'e') && walk_act(test, 'a'));
    walk_run();
    CHECK(test, walk_act(test, 'l'));
    walk_run();
    CHECK(test, walk_now()->message_count == 1u && walk_now()->messages[0].text == walk_now()->approved_text);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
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

static void step_types_the_number(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story));
    walk_run();
    CHECK(test, walk_take_named(test, "resolve"));
    walk_run();
}

static void step_lists_are_silent(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0"));
}

static void step_the_typed_number_is_named(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("Simple does not change the old post, so correct it there by hand"));
    CHECK(test, approval_kit_says(" action=approve ") && !approval_kit_says("it replaces the old text there"));
}

static void step_nothing_is_left_to_correct(ctest_t *test, bool is_hidden) {
    if (!is_hidden) step_lists_are_silent(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says(" action=resolve "));
    CHECK(test, approval_kit_says("the event is hidden in the calendar") == is_hidden);
}

static void step_approves_and_corrects(ctest_t *test, const char *story, char later) {
    char pub_id[WALK_HEX] = "";
    const uint32_t calls = approval_kit_calls();
    step_types_the_number(test, story);
    step_the_typed_number_is_named(test);
    CHECK(test, walk_act(test, 'a'));
    if (later != '\0') CHECK(test, walk_act(test, later));
    walk_run();
    CHECK(test, step_reads_the_id(test, pub_id) && step_word_is_taken(test, pub_id, "online"));
    walk_run();
    step_nothing_is_left_to_correct(test, later == 'H');
    CHECK(test, approval_kit_calls() <= calls + 1u && walk_online() == 1u);
}

static void t_step_a_typed_number_is_corrected_by_hand(ctest_t *test) {
    step_approves_and_corrects(test, "yR", '\0');
    step_approves_and_corrects(test, "ym", '\0');
    step_approves_and_corrects(test, "yR", 'H');
    step_approves_and_corrects(test, "yR", 'E');
}

static void t_step_a_typed_number_after_the_end_asks_nobody(ctest_t *test) {
    step_types_the_number(test, "yR");
    CHECK(test, walk_act(test, 'a') && walk_act(test, 'O'));
    walk_run();
    step_lists_are_silent(test);
}

static void t_step_a_typed_number_of_a_hidden_event(ctest_t *test) {
    static const char *const STORIES[] = {"yRH", "ymH"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        step_types_the_number(test, STORIES[index]);
        CHECK(test, walk_act(test, 'e'));
        walk_run();
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(" action=reject "));
        CHECK(test, walk_take_named(test, "reject"));
    }
}

static void t_step_a_finished_event_asks_nobody(ctest_t *test) {
    static const char *const STORIES[] = {"leafO", "leafEO", "leVaRO", "leaVRO", "lVRrO", "lVmrO", "lCVmrO", "lCDmrO",
                                           "lVRarO", "lVmarO", "lCmarO", "leVarEOV", "leVarOEV", "leVarOV"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_run();
        step_lists_are_silent(test);
    }
}

static void t_step_a_change_of_a_completed_event_ends_the_notice(ctest_t *test) {
    CHECK(test, walk_play(test, "lmrE"));
    walk_run();
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1 "));
    CHECK(test, !approval_kit_says("this notice stays") && walk_act(test, 'e') && walk_act(test, 'a') && walk_act(test, 'l'));
    walk_run();
    step_lists_are_silent(test);
}

static bool step_channel_wants_a_picture(ctest_t *test) {
    const e2e_chan_spec chan = {.channel = walk_now()->channel, .mode = EDITORIAL_MODE_API, .service = walk_now()->channel, .flags = walk_now()->flags,
                                .image_min = 2, .image_max = 4, .outcome_class = 2};
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE);
    walk_run();
    return true;
}

static void step_names_the_old_message_first(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story) && step_channel_wants_a_picture(test));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(" action=resolve pub_id="));
    CHECK(test, approval_kit_says("until then it counts as online") && !approval_kit_says("picture"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" action=resolve pub_id="));
}

static void t_step_the_old_message_comes_before_a_missing_picture(ctest_t *test) {
    CHECK(test, walk_play(test, "lwe") && step_channel_wants_a_picture(test));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("picture"));
    step_names_the_old_message_first(test, "lVwe");
    step_names_the_old_message_first(test, "lDwe");
    step_names_the_old_message_first(test, "ldwe");
}

CTEST_SUITE("posting_step_alerts", {"alerts_name_the_step_of_the_row", t_step_alerts_name_the_step_of_the_row},
            {"a_corrected_text_ends_the_refusal", t_step_a_corrected_text_ends_the_refusal},
            {"nothing_goes_out_when_the_place_is_back", t_step_nothing_goes_out_when_the_place_is_back},
            {"the_next_text_goes_out_when_the_place_is_back", t_step_the_next_text_goes_out_when_the_place_is_back},
            {"the_news_of_the_event_stay", t_step_the_news_of_the_event_stay},
            {"only_the_newest_text_can_be_corrected", t_step_only_the_newest_text_can_be_corrected},
            {"a_typed_number_is_corrected_by_hand", t_step_a_typed_number_is_corrected_by_hand},
            {"a_typed_number_after_the_end_asks_nobody", t_step_a_typed_number_after_the_end_asks_nobody},
            {"a_typed_number_of_a_hidden_event", t_step_a_typed_number_of_a_hidden_event},
            {"a_change_of_a_completed_event_ends_the_notice", t_step_a_change_of_a_completed_event_ends_the_notice},
            {"a_finished_event_asks_nobody", t_step_a_finished_event_asks_nobody},
            {"the_old_message_comes_before_a_missing_picture", t_step_the_old_message_comes_before_a_missing_picture})
