#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static void t_phase_follows_a_known_end(ctest_t *test) {
    CHECK_EQ_U64(test, posting_phase_of(1000, 2000, 999), POSTING_PHASE_AHEAD);
    CHECK_EQ_U64(test, posting_phase_of(1000, 2000, 1000), POSTING_PHASE_BEGUN);
    CHECK_EQ_U64(test, posting_phase_of(1000, 2000, 1999), POSTING_PHASE_BEGUN);
    CHECK_EQ_U64(test, posting_phase_of(1000, 2000, 2000), POSTING_PHASE_OVER);
}

static void t_phase_without_an_end_lasts_a_day(ctest_t *test) {
    CHECK_EQ_U64(test, POSTING_PHASE_UNKNOWN_END_S, 86400);
    CHECK_EQ_U64(test, posting_phase_of(1000, 0, 87399), POSTING_PHASE_BEGUN);
    CHECK_EQ_U64(test, posting_phase_of(1000, 0, 87400), POSTING_PHASE_OVER);
    CHECK_EQ_U64(test, posting_phase_of(1000, 1000, 87399), POSTING_PHASE_BEGUN);
}

static void t_phase_without_a_start_or_a_clock_is_ahead(ctest_t *test) {
    CHECK_EQ_U64(test, posting_phase_of(0, 0, INT64_MAX), POSTING_PHASE_AHEAD);
    CHECK_EQ_U64(test, posting_phase_of(INT64_MIN, 5, INT64_MAX), POSTING_PHASE_AHEAD);
    CHECK_EQ_U64(test, posting_phase_of(1000, 2000, INT64_MIN), POSTING_PHASE_AHEAD);
    CHECK_EQ_U64(test, posting_phase_of(INT64_MAX, INT64_MAX, INT64_MAX), POSTING_PHASE_BEGUN);
    CHECK_EQ_U64(test, posting_phase_of(1, 0, INT64_MAX), POSTING_PHASE_OVER);
}

CTEST_SUITE("posting_phase",
            {"follows_a_known_end", t_phase_follows_a_known_end},
            {"without_an_end_lasts_a_day", t_phase_without_an_end_lasts_a_day},
            {"without_a_start_or_a_clock_is_ahead", t_phase_without_a_start_or_a_clock_is_ahead})
