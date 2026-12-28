#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

static const char OPEN_ACTS[] = "clfxyvbaerwpCDTOSYNXBMIKLAuVdGUqJF<~^-";
static const char OPEN_LAST[] = "; at the end switch publishing on with switch_set, ";

static bool open_asks_for_more(ctest_t *test) {
    const char *gate;
    const char *step;
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    gate = strstr(approval_kit_reply(), OPEN_LAST);
    if (gate == NULL) return false;
    for (step = gate; step > approval_kit_reply() && strncmp(step, " do=", 4u) != 0; step--) {
    }
    const char *change = strstr(step, "edit");
    const char *take_back = strstr(step, "withdraw");
    return (change != NULL && change < gate) || (take_back != NULL && take_back < gate);
}

static uint32_t open_judge(ctest_t *test, const char *story) {
    uint32_t calls;
    if (!walk_play(test, story) || walk_now()->is_off == 0u || !open_asks_for_more(test)) return 0u;
    calls = approval_kit_calls();
    CHECK(test, walk_act(test, 's'));
    walk_run();
    walk_pass(1000u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    return 1u;
}

static void open_play(ctest_t *test, const char *start) {
    char story[WALK_STORY];
    uint32_t judged = 0u;
    for (const char *act = OPEN_ACTS; *act != '\0'; act++) {
        (void)snprintf(story, sizeof story, "%ss%c", start, *act);
        judged += open_judge(test, story);
        (void)snprintf(story, sizeof story, "%s%cs", start, *act);
        judged += open_judge(test, story);
    }
    CHECK(test, judged > 0u);
}

static void t_open_first_of_a_planned_post(ctest_t *test) {
    open_play(test, "n");
}

static void t_open_first_of_an_approved_correction(ctest_t *test) {
    open_play(test, "nlea");
}

static void t_open_first_of_a_refused_post(ctest_t *test) {
    open_play(test, "nf");
}

static void t_open_first_of_a_correction_with_an_event(ctest_t *test) {
    open_play(test, "lea");
}

CTEST_SUITE("posting_open_first",
            {"of_a_planned_post", t_open_first_of_a_planned_post},
            {"of_an_approved_correction", t_open_first_of_an_approved_correction},
            {"of_a_refused_post", t_open_first_of_a_refused_post},
            {"of_a_correction_with_an_event", t_open_first_of_a_correction_with_an_event})
