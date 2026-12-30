#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { REJECT_TWO_DAYS_S = 172800 };

static void reject_lists_do_not_say(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says(words));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says(words));
}

static void reject_sends_nothing(ctest_t *test, const char *later) {
    const uint32_t calls = approval_kit_calls();
    for (size_t index = 0; later[index] != 0; index++) (void)walk_act(test, later[index]);
    walk_pass(REJECT_TWO_DAYS_S);
    reject_lists_do_not_say(test, "rev=2 ch=1 state=failed");
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK_EQ_U64(test, walk_online(), 1);
}

static void t_reject_gives_up_a_text_that_never_left(ctest_t *test) {
    static const char *const STORIES[] = {"leaV", "leaVT", "leaVTO", "leaCT", "leCaT", "leCa", "leVa"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_settle(test);
        CHECK(test, walk_act(test, 'r') && approval_kit_says("; the old post stays online"));
        reject_lists_do_not_say(test, " action=reject ");
        reject_sends_nothing(test, "S");
    }
}

static void t_reject_gives_up_a_text_that_a_person_did_not_find(ctest_t *test) {
    static const char *const STORIES[] = {"leaxC", "leaxCD", "leaxT"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        char word[96];
        CHECK(test, walk_play(test, STORIES[index]));
        walk_settle(test);
        CHECK(test, !walk_act(test, 'r'));
        (void)snprintf(word, sizeof word, "{\"pub_id\":\"%s\",\"outcome\":\"not_online\"}", walk_now()->call.pub_id);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, word));
        CHECK(test, walk_act(test, 'r'));
        reject_lists_do_not_say(test, " action=reject ");
        reject_sends_nothing(test, "S");
    }
}

static void t_reject_is_refused_while_the_text_can_be_out(ctest_t *test) {
    static const char *const STORIES[] = {"lea", "leac", "leax", "leacl"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        CHECK(test, !walk_act(test, 'r'));
    }
}

static void reject_new_text_arrives(ctest_t *test) {
    CHECK(test, walk_act(test, 'e') && walk_act(test, 'a') && walk_act(test, 'c') && walk_act(test, 'l'));
    walk_settle(test);
    CHECK_EQ_U64(test, walk_now()->message_count, 1);
}

static void reject_both_lists_say(ctest_t *test, const char *alerts, const char *waiting) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(alerts));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(waiting));
}

static void t_reject_ends_the_row_of_a_post_without_an_event(ctest_t *test) {
    static const char *const STORIES[] = {"nleCa", "nleCaO"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_settle(test);
        reject_both_lists_say(test, " action=reject ", " action=reject ");
        CHECK(test, walk_act(test, 'r') && approval_kit_says("; the old post stays online"));
        reject_both_lists_say(test, "alerts: 0", "waiting: 0");
        reject_sends_nothing(test, "");
    }
}

static uint32_t reject_rows_of(ctest_t *test, uint16_t tool, const char *none, const char *words) {
    CHECK(test, approval_kit_tool(test, tool, "{}"));
    if (approval_kit_says(none)) return 0;
    CHECK(test, approval_kit_says(words));
    return approval_kit_says(" action=reject ") ? 1u : 0u;
}

static void reject_ends_it(ctest_t *test, const char *story, const char *words) {
    uint32_t rows = 0;
    CHECK(test, walk_play(test, story));
    walk_settle(test);
    rows = reject_rows_of(test, POSTING_TOOL_ALERTS, "alerts: 0", words);
    rows += reject_rows_of(test, POSTING_TOOL_WAITING, "waiting: 0", words);
    CHECK(test, rows > 0);
    CHECK(test, walk_act(test, 'r') && approval_kit_says("; the old post stays online"));
    reject_lists_do_not_say(test, " action=reject ");
    reject_sends_nothing(test, "");
}

static void t_reject_is_the_way_when_the_destination_changed(ctest_t *test) {
    static const char *const STORIES[] = {"ncdla", "nTdla", "nOdla", "ncdOla", "nTdOla", "ncVla", "nleVa", "nleaV", "leaV", "QpleVa", "QpleaV",
                                          "QNBleVa", "QNBleaV", "2nltteVa", "2nltteaV", "2QtNBleaV"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) reject_ends_it(test, STORIES[index], "set it again with route_ids_set");
}

static void t_reject_is_the_way_when_the_channel_cannot_change_it(ctest_t *test) {
    static const char *const STORIES[] = {"leCa", "leCDa", "lCRa"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        reject_ends_it(test, STORIES[index], "if the old text is right, or you correct it there by hand, call reject; if it is wrong, call withdraw");
    }
}

static void t_reject_keeps_the_old_text_of_a_channel_by_hand(ctest_t *test) {
    static const char *const STORIES[] = {"leIa", "leaI", "leIaA"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_settle(test);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("if the old text is right"));
        CHECK(test, walk_act(test, 'r') && approval_kit_says("; the old post stays online"));
        reject_both_lists_say(test, "alerts: 0", "waiting: 0");
        reject_sends_nothing(test, "");
    }
}

static void t_reject_is_the_way_when_the_event_has_begun(ctest_t *test) {
    static const char *const STORIES[] = {"leaVT", "leaCT"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        reject_ends_it(test, STORIES[index], "call reject; if the text that is online is wrong, correct it there by hand");
    }
}

static void reject_event_row_stays(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1 "));
    CHECK(test, approval_kit_says("the event of a live post changed") && approval_kit_says("if its text is wrong"));
}

static void t_reject_leaves_the_row_of_an_event_that_changed(ctest_t *test) {
    static const char *const STORIES[] = {"lCRa", "lCma", "lVRa", "lVma", "lmaV", "lRaV", "lCmaT", "lCmea", "lCRea"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_settle(test);
        CHECK(test, walk_act(test, 'r') && approval_kit_says("; the old post stays online"));
        reject_event_row_stays(test);
        CHECK(test, walk_act(test, 'S'));
        reject_event_row_stays(test);
        reject_sends_nothing(test, "");
        CHECK(test, walk_event_is_over());
        reject_both_lists_say(test, "alerts: 0", "waiting: 0");
    }
}

static void t_reject_then_the_next_text_changes_the_old_post(ctest_t *test) {
    static const char *const STORIES[] = {"leVa", "leda"};
    static const char *const BACK[] = {"V", "U"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]) && walk_act(test, 'r'));
        reject_sends_nothing(test, BACK[index]);
        CHECK(test, walk_play(test, STORIES[index]) && walk_act(test, 'r') && walk_act(test, BACK[index][0]));
        reject_new_text_arrives(test);
        CHECK_EQ_U64(test, walk_now()->messages[0].text, 2);
    }
}

static void t_reject_is_named_where_the_old_post_cannot_be_changed(ctest_t *test) {
    CHECK(test, walk_play(test, "leCaH"));
    walk_settle(test);
    reject_lists_do_not_say(test, "publish");
    CHECK(test, walk_play(test, "lCReH"));
    walk_settle(test);
    reject_lists_do_not_say(test, "publish");
    CHECK(test, approval_kit_says(" action=reject ") && walk_act(test, 'r'));
    CHECK_EQ_U64(test, walk_online(), 1);
}

static void t_reject_promises_no_destination_where_the_channel_cannot_change(ctest_t *test) {
    static const char *const STORIES[] = {"leaCV", "leaVC", "leVaC"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_settle(test);
        reject_lists_do_not_say(test, "route_ids_set");
        CHECK(test, approval_kit_says(" action=reject ") && approval_kit_says("cannot change a post"));
    }
}

static void t_reject_is_not_named_where_the_old_post_can_be_changed(ctest_t *test) {
    CHECK(test, walk_play(test, "leaVTV"));
    walk_settle(test);
    reject_lists_do_not_say(test, " action=reject ");
    CHECK(test, approval_kit_says(" action=edit "));
    reject_new_text_arrives(test);
}

static void t_a_deletion_that_waits_ends_with_the_word_of_a_person(ctest_t *test) {
    CHECK(test, walk_play(test, "lIw"));
    walk_settle(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    walk_now()->messages[0].is_online = 0;
    CHECK(test, walk_take_named(test, "resolve"));
    CHECK(test, walk_act(test, 'A'));
    walk_pass(REJECT_TWO_DAYS_S);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_an_approval_while_the_place_was_away_becomes_a_change(ctest_t *test) {
    CHECK(test, walk_play(test, "leVa"));
    walk_settle(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("by itself"));
    CHECK(test, walk_act(test, 'V') && walk_act(test, 'c') && walk_act(test, 'l'));
    walk_pass(REJECT_TWO_DAYS_S);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK_EQ_U64(test, walk_now()->message_count, 1);
    CHECK_EQ_U64(test, walk_now()->messages[0].text, 1);
}

CTEST_SUITE("posting_walk_reject",
            {"gives_up_a_text_that_never_left", t_reject_gives_up_a_text_that_never_left},
            {"gives_up_a_text_that_a_person_did_not_find", t_reject_gives_up_a_text_that_a_person_did_not_find},
            {"is_refused_while_the_text_can_be_out", t_reject_is_refused_while_the_text_can_be_out},
            {"ends_the_row_of_a_post_without_an_event", t_reject_ends_the_row_of_a_post_without_an_event},
            {"is_the_way_when_the_destination_changed", t_reject_is_the_way_when_the_destination_changed},
            {"is_the_way_when_the_channel_cannot_change_it", t_reject_is_the_way_when_the_channel_cannot_change_it},
            {"keeps_the_old_text_of_a_channel_by_hand", t_reject_keeps_the_old_text_of_a_channel_by_hand},
            {"is_the_way_when_the_event_has_begun", t_reject_is_the_way_when_the_event_has_begun},
            {"leaves_the_row_of_an_event_that_changed", t_reject_leaves_the_row_of_an_event_that_changed},
            {"then_the_next_text_changes_the_old_post", t_reject_then_the_next_text_changes_the_old_post},
            {"is_named_where_the_old_post_cannot_be_changed", t_reject_is_named_where_the_old_post_cannot_be_changed},
            {"promises_no_destination_where_the_channel_cannot_change", t_reject_promises_no_destination_where_the_channel_cannot_change},
            {"is_not_named_where_the_old_post_can_be_changed", t_reject_is_not_named_where_the_old_post_can_be_changed},
            {"a_deletion_that_waits_ends_with_the_word_of_a_person", t_a_deletion_that_waits_ends_with_the_word_of_a_person},
            {"an_approval_while_the_place_was_away_becomes_a_change", t_an_approval_while_the_place_was_away_becomes_a_change})
