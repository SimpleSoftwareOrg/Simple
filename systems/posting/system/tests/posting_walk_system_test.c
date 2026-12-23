#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

static const char WALK_ACTS[] = "clfxyvbaerwpmRHPkzCDTOSY";

static bool walk_is_clean(ctest_t *test, const char *story) {
    const walk_verdict *seen = walk_judge(test, story);
    for (uint32_t index = 0; index < seen->count; index++) {
        (void)fprintf(stderr, "history %s breaks rule %u: %s\n", story, (unsigned)seen->found[index].rule, seen->found[index].words);
    }
    CHECK_EQ_U64(test, seen->count, 0);
    return seen->is_played != 0;
}

static void walk_every_act_from(ctest_t *test, const char *start) {
    char story[WALK_STORY];
    uint32_t played = 0;
    CHECK(test, walk_is_clean(test, start));
    for (const char *act = WALK_ACTS; *act != '\0'; act++) {
        (void)snprintf(story, sizeof story, "%s%c", start, *act);
        if (walk_is_clean(test, story)) played += 1u;
    }
    CHECK(test, played >= 5u);
}

static void t_walk_from_a_planned_post(ctest_t *test) {
    walk_every_act_from(test, "");
}

static void t_walk_from_a_live_post(ctest_t *test) {
    walk_every_act_from(test, "l");
}

static void t_walk_from_an_approved_correction(ctest_t *test) {
    walk_every_act_from(test, "lea");
}

static void t_walk_from_a_corrected_post(ctest_t *test) {
    walk_every_act_from(test, "leal");
}

static void t_walk_from_a_refused_correction(ctest_t *test) {
    walk_every_act_from(test, "leaf");
}

static void t_walk_from_a_refused_deletion(ctest_t *test) {
    walk_every_act_from(test, "lwf");
}

static void t_walk_from_a_lost_deletion(ctest_t *test) {
    walk_every_act_from(test, "lwx");
}

static void t_walk_from_a_lost_send(ctest_t *test) {
    walk_every_act_from(test, "x");
}

static void t_walk_from_a_lost_send_that_arrived(ctest_t *test) {
    walk_every_act_from(test, "y");
}

static void t_walk_from_a_planned_post_without_an_event(ctest_t *test) {
    walk_every_act_from(test, "n");
}

static void t_walk_from_a_live_post_without_an_event(ctest_t *test) {
    walk_every_act_from(test, "nl");
}

static void t_walk_from_a_corrected_post_without_an_event(ctest_t *test) {
    walk_every_act_from(test, "nleal");
}

static void t_walk_from_a_post_written_by_hand(ctest_t *test) {
    walk_every_act_from(test, "h");
}

static void t_walk_two_corrections_ask_for_one_deletion(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "leacea"));
    CHECK(test, walk_is_clean(test, "hleacea"));
}

static void t_walk_an_open_answer_is_never_nothing_to_do(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "yTR"));
    CHECK(test, walk_is_clean(test, "xmT"));
}

static void t_walk_a_hidden_event_deletes_nothing(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "cH"));
    CHECK(test, walk_is_clean(test, "lH"));
}

static void t_walk_from_a_restart_while_a_send_is_under_way(ctest_t *test) {
    walk_every_act_from(test, "cS");
}

static void t_walk_a_send_under_way_is_no_deletion(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "cY"));
    CHECK(test, walk_is_clean(test, "hcS"));
    CHECK(test, walk_is_clean(test, "ncS"));
}

static void t_walk_an_old_hash_approves_nothing_else(ctest_t *test) {
    CHECK(test, !walk_is_clean(test, "levCb"));
    CHECK(test, !walk_is_clean(test, "hlevRb"));
}

static void t_walk_a_rejected_correction_can_be_withdrawn(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "ler"));
    CHECK(test, walk_is_clean(test, "lRr"));
}

static void t_walk_a_lost_correction_ends_with_its_message(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "leaxw"));
    CHECK(test, walk_is_clean(test, "leaceax"));
    CHECK(test, walk_is_clean(test, "hleacexa"));
}

static void t_walk_a_withdrawal_stays_wanted(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "leacwel"));
    CHECK(test, walk_is_clean(test, "hleacwle"));
    CHECK(test, walk_is_clean(test, "leackel"));
}

static void t_walk_no_second_post_goes_out_beside_a_live_one(ctest_t *test) {
    static const char *const STORIES[] = {"leCa", "hleCa", "nleCa", "lCRa", "lCma", "leaceCa"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static void t_walk_no_row_takes_down_a_good_live_post(ctest_t *test) {
    static const char *const STORIES[] = {"leCaT", "hleCaT", "leaCT", "leaCO", "lDwe", "nlDwe", "lDwea", "leC"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static void t_walk_the_week_sends_nothing_beside_a_live_post(ctest_t *test) {
    static const char *const STORIES[] = {"WpleC", "WplCR", "WpleCa"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static void t_walk_a_message_that_stays_is_told_after_every_withdrawal(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "lkDe"));
    CHECK(test, walk_is_clean(test, "lwfDe"));
    CHECK(test, walk_is_clean(test, "lwfek"));
    CHECK(test, walk_is_clean(test, "lwferk"));
    CHECK(test, walk_is_clean(test, "lwfeHk"));
    CHECK(test, walk_is_clean(test, "lwfHP"));
}

static void t_walk_a_hidden_event_is_told_while_its_post_is_online(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "lHe"));
    CHECK(test, walk_is_clean(test, "hlHe"));
    CHECK(test, walk_is_clean(test, "leHa"));
    CHECK(test, walk_is_clean(test, "lHPH"));
}

static void t_walk_an_event_shown_again_asks_for_no_withdrawal(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "hlHP"));
    CHECK(test, walk_is_clean(test, "hcHlP"));
    CHECK(test, walk_is_clean(test, "lmHP"));
    CHECK(test, walk_is_clean(test, "lRHP"));
}

static void t_walk_a_text_by_hand_is_asked_about_when_its_event_changes(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "hlR"));
    CHECK(test, walk_is_clean(test, "hlm"));
    CHECK(test, walk_is_clean(test, "hleR"));
    CHECK(test, walk_is_clean(test, "hlRHP"));
    CHECK(test, walk_is_clean(test, "hcOml"));
    CHECK(test, walk_is_clean(test, "lwfRe"));
    CHECK(test, walk_is_clean(test, "lwfme"));
}

CTEST_SUITE("posting_walk_system",
            {"planned_post", t_walk_from_a_planned_post},
            {"live_post", t_walk_from_a_live_post},
            {"approved_correction", t_walk_from_an_approved_correction},
            {"corrected_post", t_walk_from_a_corrected_post},
            {"refused_correction", t_walk_from_a_refused_correction},
            {"refused_deletion", t_walk_from_a_refused_deletion},
            {"lost_deletion", t_walk_from_a_lost_deletion},
            {"lost_send", t_walk_from_a_lost_send},
            {"lost_send_that_arrived", t_walk_from_a_lost_send_that_arrived},
            {"planned_post_without_an_event", t_walk_from_a_planned_post_without_an_event},
            {"live_post_without_an_event", t_walk_from_a_live_post_without_an_event},
            {"corrected_post_without_an_event", t_walk_from_a_corrected_post_without_an_event},
            {"post_written_by_hand", t_walk_from_a_post_written_by_hand},
            {"two_corrections_ask_for_one_deletion", t_walk_two_corrections_ask_for_one_deletion},
            {"an_open_answer_is_never_nothing_to_do", t_walk_an_open_answer_is_never_nothing_to_do},
            {"a_hidden_event_deletes_nothing", t_walk_a_hidden_event_deletes_nothing},
            {"a_restart_while_a_send_is_under_way", t_walk_from_a_restart_while_a_send_is_under_way},
            {"a_send_under_way_is_no_deletion", t_walk_a_send_under_way_is_no_deletion},
            {"an_old_hash_approves_nothing_else", t_walk_an_old_hash_approves_nothing_else},
            {"a_rejected_correction_can_be_withdrawn", t_walk_a_rejected_correction_can_be_withdrawn},
            {"a_lost_correction_ends_with_its_message", t_walk_a_lost_correction_ends_with_its_message},
            {"a_withdrawal_stays_wanted", t_walk_a_withdrawal_stays_wanted},
            {"no_second_post_goes_out_beside_a_live_one", t_walk_no_second_post_goes_out_beside_a_live_one},
            {"the_week_sends_nothing_beside_a_live_post", t_walk_the_week_sends_nothing_beside_a_live_post},
            {"no_row_takes_down_a_good_live_post", t_walk_no_row_takes_down_a_good_live_post},
            {"a_message_that_stays_is_told_after_every_withdrawal", t_walk_a_message_that_stays_is_told_after_every_withdrawal},
            {"a_hidden_event_is_told_while_its_post_is_online", t_walk_a_hidden_event_is_told_while_its_post_is_online},
            {"an_event_shown_again_asks_for_no_withdrawal", t_walk_an_event_shown_again_asks_for_no_withdrawal},
            {"a_text_by_hand_is_asked_about_when_its_event_changes", t_walk_a_text_by_hand_is_asked_about_when_its_event_changes})
