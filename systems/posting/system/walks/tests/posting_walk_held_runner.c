#include <stdio.h>

#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static const char HELD_ACT_SET[] = "clfxyvbaerwpCDTOSYNXBMIKLAuVdGUqJFs<~^-567890";

static void posting_walk_held_judge_one(ctest_t *test, const char *story, posting_walk_weekly_counts *counts) {
    const walk_verdict *verdict = walk_judge_strict(test, story);
    if (verdict->is_played != 0) counts->played += 1u;
    else counts->missed += 1u;
    posting_walk_weekly_check_verdict(test, story, verdict);
}

void posting_walk_held_run_slice(ctest_t *test, const posting_walk_weekly_slice *slice) {
    posting_walk_weekly_counts counts = {0};
    char story[WALK_STORY];
    (void)snprintf(story, sizeof story, "%s%c", slice->start, slice->first_act);
    posting_walk_held_judge_one(test, story, &counts);
    for (uint32_t index = 0; index < HELD_ACT_TOTAL; index++) {
        (void)snprintf(story, sizeof story, "%s%c%c", slice->start, slice->first_act, HELD_ACT_SET[index]);
        posting_walk_held_judge_one(test, story, &counts);
    }
    if (counts.played != slice->expected_played || counts.missed != slice->expected_missed) {
        (void)fprintf(stderr, "HELD start=%s act=%c played=%u (exp %u) missed=%u (exp %u)\n",
                      slice->start, slice->first_act, (unsigned)counts.played, (unsigned)slice->expected_played,
                      (unsigned)counts.missed, (unsigned)slice->expected_missed);
    }
    posting_kit_u64(test, counts.played, slice->expected_played, __LINE__);
    posting_kit_u64(test, counts.missed, slice->expected_missed, __LINE__);
}
