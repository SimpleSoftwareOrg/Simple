#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_stand_names.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { ACCEPTED_PARTS = 6 };

static uint32_t accepted_steps;

static bool accepted_is_about_alerts(const walk_finding *found) {
    if (found->rule == WALK_RULE_NO_END) return true;
    if (found->rule != WALK_RULE_NAMED_STEP) return false;
    return strncmp(found->words, "alerts names", 12) == 0 || strncmp(found->words, "after ", 6) == 0;
}

static void accepted_at_once(ctest_t *test, const char *story) {
    const walk_verdict *seen = walk_judge(test, story);
    CHECK(test, seen->is_played != 0);
    for (uint32_t index = 0; index < seen->count; index++) {
        if (accepted_is_about_alerts(&seen->found[index])) CHECK_EQ_STR(test, seen->found[index].words, story);
    }
}

static bool accepted_has_an_act(ctest_t *test) {
    static const char *const ACTS[] = {"resolve", "reject", "approve", "edit", "withdraw", "schedule", "route_ids_set"};
    char action[32];
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    for (size_t index = 0; index < sizeof ACTS / sizeof ACTS[0]; index++) {
        (void)snprintf(action, sizeof action, " action=%s ", ACTS[index]);
        if (approval_kit_says(action)) return true;
    }
    return false;
}

static bool accepted_takes_a_step(ctest_t *test) {
    const bool was_ahead = walk_clock() < walk_now()->start_utc;
    return walk_take_first(test) || (was_ahead && walk_clock() >= walk_now()->start_utc);
}

static void accepted_an_hour_later(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story));
    walk_run();
    walk_settle(test);
    if (!accepted_has_an_act(test)) return;
    accepted_steps += 1u;
    CHECK_EQ_STR(test, accepted_takes_a_step(test) ? "" : approval_kit_reply(), "");
}

static void accepted_part(ctest_t *test, uint32_t part) {
    char story[WALK_STORY];
    uint32_t place = 0;
    int used = 0;
    accepted_steps = 0;
    for (uint32_t row = 0; row < STAND_ROWS; row++) {
        for (const char *next = STAND_NAMES[row].stories; sscanf(next, "%63s%n", story, &used) == 1; next += used) {
            if (place++ % ACCEPTED_PARTS != part) continue;
            accepted_at_once(test, story);
            accepted_an_hour_later(test, story);
        }
    }
    CHECK(test, accepted_steps > 5u);
}

static bool accepted_may_stay(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story));
    walk_run();
    return walk_may_leave_a_notice();
}

static void t_accepted_a_notice_stays_only_where_no_call_ends_it(ctest_t *test) {
    static const char *const STAYS[] = {"leVaR", "leafdR", "lCmr", "lCmE", "lVmrE"};
    static const char *const ENDS[] = {"lea", "lR", "leVaRV", "leaVw", "lVRrw", "leVaRO", "lVRrk", "nleV", "nleCa", "nled"};
    CHECK(test, walk_notice_lasts("alert do=correct it there by hand; this notice stays until the event is over"));
    CHECK(test, !walk_notice_lasts("alert do=correct it there by hand"));
    for (size_t index = 0; index < sizeof STAYS / sizeof STAYS[0]; index++) CHECK(test, accepted_may_stay(test, STAYS[index]));
    for (size_t index = 0; index < sizeof ENDS / sizeof ENDS[0]; index++) CHECK(test, !accepted_may_stay(test, ENDS[index]));
}

static void t_accepted_every_story_with_such_a_notice_is_clean(ctest_t *test) {
    static const char *const STORIES[] = {"leVaR", "leaVR", "lVRr",  "lVmr",   "lVmar",  "lVm",  "lVR",  "leVaRT", "lVmrE", "lVmrEe",
                                          "lCmrE", "lCmrEe", "lCDmrE", "lCmE", "lCmT", "lCVmE", "leafd", "leacfd", "leafdR", "leafdm"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static void t_accepted_an_old_message_that_has_to_go_is_clean(ctest_t *test) {
    static const char *const STORIES[] = {"lwfeH", "lVweaHe", "ldwUeaeH", "ldweH", "lVweaVT", "ldweaUT"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static bool accepted_finds(const walk_verdict *seen, const char *words) {
    for (uint32_t index = 0; index < seen->count; index++) {
        if (seen->found[index].rule == WALK_RULE_NO_END && strncmp(seen->found[index].words, words, strlen(words)) == 0) return true;
    }
    return false;
}

static void t_accepted_an_endless_notice_is_still_found(ctest_t *test) {
    static const char CALL[] = "a notice stays, and Simple or a call could end it: ";
    static const char LATE[] = "a notice stays after the event is over: ";
    const walk_verdict *seen;
    CHECK(test, accepted_may_stay(test, "leVaR"));
    seen = walk_judge_from_here(test);
    CHECK(test, !accepted_finds(seen, CALL) && !accepted_finds(seen, LATE));
    CHECK(test, accepted_may_stay(test, "leVaR"));
    walk_now()->place = walk_now()->messages[0].place;
    CHECK(test, accepted_finds(walk_judge_from_here(test), CALL));
    CHECK(test, accepted_may_stay(test, "leVaR"));
    walk_now()->start_utc = walk_clock() - 2 * 86400;
    CHECK(test, walk_event_is_over() && accepted_finds(walk_judge_from_here(test), LATE));
}

static void t_accepted_the_first_part(ctest_t *test) { accepted_part(test, 0); }

static void t_accepted_the_second_part(ctest_t *test) { accepted_part(test, 1); }

static void t_accepted_the_third_part(ctest_t *test) { accepted_part(test, 2); }

static void t_accepted_the_fourth_part(ctest_t *test) { accepted_part(test, 3); }

static void t_accepted_the_fifth_part(ctest_t *test) { accepted_part(test, 4); }

static void t_accepted_the_sixth_part(ctest_t *test) { accepted_part(test, 5); }

CTEST_SUITE("posting_step_accepted", {"a_notice_stays_only_where_no_call_ends_it", t_accepted_a_notice_stays_only_where_no_call_ends_it},
            {"every_story_with_such_a_notice_is_clean", t_accepted_every_story_with_such_a_notice_is_clean},
            {"an_old_message_that_has_to_go_is_clean", t_accepted_an_old_message_that_has_to_go_is_clean},
            {"an_endless_notice_is_still_found", t_accepted_an_endless_notice_is_still_found},
            {"the_first_part", t_accepted_the_first_part}, {"the_second_part", t_accepted_the_second_part},
            {"the_third_part", t_accepted_the_third_part}, {"the_fourth_part", t_accepted_the_fourth_part},
            {"the_fifth_part", t_accepted_the_fifth_part}, {"the_sixth_part", t_accepted_the_sixth_part})
