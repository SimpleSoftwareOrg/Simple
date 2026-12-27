#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

static void walk_switches_from(ctest_t *test, const char *start, uint32_t playable) {
    static const char *const ENDS[] = {"I", "IS", "IA", "IAS", "IAa", "IAw", "Ia", "Ie", "Ip", "Iw", "IwA", "Ik"};
    char story[WALK_STORY];
    uint32_t played = 0;
    for (size_t index = 0; index < sizeof ENDS / sizeof ENDS[0]; index++) {
        (void)snprintf(story, sizeof story, "%s%s", start, ENDS[index]);
        if (walk_is_clean(test, story)) played += 1u;
    }
    CHECK_EQ_U64(test, played, playable);
}

static void t_walk_the_event_changes_after_the_switch(ctest_t *test) {
    static const char *const STORIES[] = {"IT", "nIT", "lIT", "lIm", "lIR", "leIT", "leIm", "leIR", "leaIm", "leaIR", "lwIT", "lwIm", "lwIR"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static void t_walk_the_switch_to_by_hand_before_a_send(ctest_t *test) {
    walk_switches_from(test, "", 8);
    walk_switches_from(test, "h", 8);
    walk_switches_from(test, "n", 7);
}

static void t_walk_the_switch_to_by_hand_with_a_live_post(ctest_t *test) {
    walk_switches_from(test, "l", 8);
    walk_switches_from(test, "le", 11);
    walk_switches_from(test, "lea", 8);
}

static void t_walk_the_switch_to_by_hand_with_a_withdrawal(ctest_t *test) {
    walk_switches_from(test, "lw", 9);
    walk_switches_from(test, "lk", 8);
}

static void t_walk_the_switch_to_by_hand_with_a_lost_answer(ctest_t *test) {
    walk_switches_from(test, "x", 8);
    walk_switches_from(test, "y", 8);
}

static void t_walk_the_switch_to_by_hand_with_a_lost_change(ctest_t *test) {
    walk_switches_from(test, "leax", 8);
    walk_switches_from(test, "lwx", 5);
}

CTEST_SUITE("posting_walk_hand",
            {"the_event_changes_after_the_switch", t_walk_the_event_changes_after_the_switch},
            {"the_switch_to_by_hand_before_a_send", t_walk_the_switch_to_by_hand_before_a_send},
            {"the_switch_to_by_hand_with_a_live_post", t_walk_the_switch_to_by_hand_with_a_live_post},
            {"the_switch_to_by_hand_with_a_withdrawal", t_walk_the_switch_to_by_hand_with_a_withdrawal},
            {"the_switch_to_by_hand_with_a_lost_answer", t_walk_the_switch_to_by_hand_with_a_lost_answer},
            {"the_switch_to_by_hand_with_a_lost_change", t_walk_the_switch_to_by_hand_with_a_lost_change})
