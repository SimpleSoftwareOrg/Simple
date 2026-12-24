#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_stand_names.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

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

static void accepted_an_hour_later(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story));
    walk_run();
    walk_settle(test);
    if (!accepted_has_an_act(test)) return;
    accepted_steps += 1u;
    CHECK_EQ_STR(test, walk_take_first(test) ? "" : approval_kit_reply(), "");
}

static void accepted_part(ctest_t *test, uint32_t part) {
    char story[WALK_STORY];
    uint32_t place = 0;
    int used = 0;
    accepted_steps = 0;
    for (uint32_t row = 0; row < STAND_ROWS; row++) {
        for (const char *at = STAND_NAMES[row].stories; sscanf(at, "%63s%n", story, &used) == 1; at += used) {
            if (place++ % ACCEPTED_PARTS != part) continue;
            accepted_at_once(test, story);
            accepted_an_hour_later(test, story);
        }
    }
    CHECK(test, accepted_steps > 5u);
}

static void t_accepted_the_first_part(ctest_t *test) { accepted_part(test, 0); }

static void t_accepted_the_second_part(ctest_t *test) { accepted_part(test, 1); }

static void t_accepted_the_third_part(ctest_t *test) { accepted_part(test, 2); }

static void t_accepted_the_fourth_part(ctest_t *test) { accepted_part(test, 3); }

static void t_accepted_the_fifth_part(ctest_t *test) { accepted_part(test, 4); }

static void t_accepted_the_sixth_part(ctest_t *test) { accepted_part(test, 5); }

CTEST_SUITE("posting_step_accepted", {"the_first_part", t_accepted_the_first_part}, {"the_second_part", t_accepted_the_second_part},
            {"the_third_part", t_accepted_the_third_part}, {"the_fourth_part", t_accepted_the_fourth_part},
            {"the_fifth_part", t_accepted_the_fifth_part}, {"the_sixth_part", t_accepted_the_sixth_part})
