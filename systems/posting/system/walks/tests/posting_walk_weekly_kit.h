#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_WEEKLY_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WALK_WEEKLY_KIT_H

#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum {
    WEEKLY_ACT_TOTAL = 39,
    WEEKLY_SLICE_MAX = 40
};

typedef struct posting_walk_weekly_known {
    const char *story;
    const char *expected;
    const char *why;
    uint32_t rule;
    uint32_t reserved;
} posting_walk_weekly_known;

typedef struct posting_walk_weekly_counts {
    uint32_t played;
    uint32_t missed;
} posting_walk_weekly_counts;

typedef struct posting_walk_weekly_slice {
    const char *start;
    uint32_t expected_played;
    uint32_t expected_missed;
    char first_act;
    uint8_t reserved[3];
} posting_walk_weekly_slice;

typedef struct posting_walk_weekly_range {
    const char *start;
    uint32_t first_idx;
    uint32_t end_idx;
    uint32_t expected_played;
    uint32_t expected_missed;
} posting_walk_weekly_range;

void posting_walk_weekly_check_verdict(ctest_t *test, const char *story, const walk_verdict *verdict);
void posting_walk_weekly_check_known_table(ctest_t *test);
void posting_walk_weekly_run_extra_known(ctest_t *test);
void posting_walk_weekly_run_base(ctest_t *test, const char *start, bool expected_played);
void posting_walk_weekly_run_slice(ctest_t *test, const posting_walk_weekly_slice *slice);
void posting_walk_weekly_run_range(ctest_t *test, const posting_walk_weekly_range *range);
void posting_walk_weekly_run_zero_acts(ctest_t *test, const char *start, const char *acts);

#endif
