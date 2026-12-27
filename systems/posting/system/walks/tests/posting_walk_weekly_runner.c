#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/walks/tests/posting_walk_weekly_kit.h"

static const char WEEKLY_ACT_SET[] = "clfxyvbaerwpCDTOSYNXBMIKLAuVdGUqJFs<~^-";

static void posting_walk_weekly_judge_one(ctest_t *test, const char *story, posting_walk_weekly_counts *counts) {
    const walk_verdict *verdict = walk_judge_strict(test, story);
    if (verdict->is_played != 0) counts->played += 1u;
    else counts->missed += 1u;
    posting_walk_weekly_check_verdict(test, story, verdict);
}

void posting_walk_weekly_run_base(ctest_t *test, const char *start, bool expected_played) {
    const walk_verdict *verdict = walk_judge_strict(test, start);
    posting_kit_u64(test, verdict->is_played, expected_played ? 1u : 0u, __LINE__);
    posting_walk_weekly_check_verdict(test, start, verdict);
}

static void posting_walk_weekly_report_mismatch(const posting_walk_weekly_slice *slice,
                                                const posting_walk_weekly_counts *counts,
                                                const char *missed_names) {
    (void)fprintf(stderr, "SLICE start=%s act=%c played=%u (exp %u) missed=%u (exp %u) unplayed=%s\n",
                  slice->start, slice->first_act,
                  (unsigned)counts->played, (unsigned)slice->expected_played,
                  (unsigned)counts->missed, (unsigned)slice->expected_missed,
                  missed_names);
}

static size_t posting_walk_weekly_add_name(char *names, size_t length, char act) {
    if (length > WEEKLY_SLICE_MAX) return length;
    names[length] = act;
    names[length + 1u] = '\0';
    return length + 1u;
}

void posting_walk_weekly_run_slice(ctest_t *test, const posting_walk_weekly_slice *slice) {
    posting_walk_weekly_counts counts = {0};
    char story[WALK_STORY];
    char missed_names[WEEKLY_SLICE_MAX + 2] = "";
    size_t missed_len = 0u;
    (void)snprintf(story, sizeof story, "%s%c", slice->start, slice->first_act);
    posting_walk_weekly_judge_one(test, story, &counts);
    for (size_t index = 0; index < WEEKLY_ACT_TOTAL; index++) {
        const uint32_t before = counts.missed;
        (void)snprintf(story, sizeof story, "%s%c%c", slice->start, slice->first_act, WEEKLY_ACT_SET[index]);
        posting_walk_weekly_judge_one(test, story, &counts);
        if (counts.missed > before) missed_len = posting_walk_weekly_add_name(missed_names, missed_len, WEEKLY_ACT_SET[index]);
    }
    if (counts.played != slice->expected_played || counts.missed != slice->expected_missed) {
        posting_walk_weekly_report_mismatch(slice, &counts, missed_names);
    }
    posting_kit_u64(test, counts.played, slice->expected_played, __LINE__);
    posting_kit_u64(test, counts.missed, slice->expected_missed, __LINE__);
}

void posting_walk_weekly_run_range(ctest_t *test, const posting_walk_weekly_range *range) {
    posting_walk_weekly_counts counts = {0};
    char story[WALK_STORY];
    if (range->first_idx == 0u) posting_walk_weekly_judge_one(test, range->start, &counts);
    for (uint32_t first = range->first_idx; first < range->end_idx && first < WEEKLY_ACT_TOTAL; first++) {
        (void)snprintf(story, sizeof story, "%s%c", range->start, WEEKLY_ACT_SET[first]);
        posting_walk_weekly_judge_one(test, story, &counts);
        for (size_t second = 0; second < WEEKLY_ACT_TOTAL; second++) {
            (void)snprintf(story, sizeof story, "%s%c%c", range->start, WEEKLY_ACT_SET[first], WEEKLY_ACT_SET[second]);
            posting_walk_weekly_judge_one(test, story, &counts);
        }
    }
    posting_kit_u64(test, counts.played, range->expected_played, __LINE__);
    posting_kit_u64(test, counts.missed, range->expected_missed, __LINE__);
}

void posting_walk_weekly_run_zero_acts(ctest_t *test, const char *start, const char *acts) {
    for (const char *ptr = acts; *ptr != '\0'; ptr++) {
        const posting_walk_weekly_slice slice = {start, 0u, WEEKLY_SLICE_MAX, *ptr, {0}};
        posting_walk_weekly_run_slice(test, &slice);
    }
}
