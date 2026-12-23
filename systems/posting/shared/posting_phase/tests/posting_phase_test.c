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

static void t_phase_of_a_post_without_an_event_stays_ahead(ctest_t *test) {
    uint8_t event_id[POSTING_APPROVAL_ID_BYTES] = {1};
    CHECK_EQ_I64(test, posting_phase_start_of(event_id, 1000), 1000);
    posting_approval_mark_no_event(event_id);
    CHECK_EQ_I64(test, posting_phase_start_of(event_id, 1000), 0);
    CHECK_EQ_U64(test, posting_phase_of(posting_phase_start_of(event_id, 1000), 0, INT64_MAX), POSTING_PHASE_AHEAD);
}

static void t_phase_of_an_event_that_starts_at_zero_is_not_one_without_a_start(ctest_t *test) {
    uint8_t event_id[POSTING_APPROVAL_ID_BYTES] = {1};
    CHECK_EQ_I64(test, posting_phase_start_of(event_id, 0), 0);
    CHECK(test, !posting_phase_never_starts(event_id));
    posting_approval_mark_no_event(event_id);
    CHECK(test, posting_phase_never_starts(event_id));
}

CTEST_SUITE("posting_phase",
            {"of_an_event_that_starts_at_zero_is_not_one_without_a_start", t_phase_of_an_event_that_starts_at_zero_is_not_one_without_a_start},
            {"of_a_post_without_an_event_stays_ahead", t_phase_of_a_post_without_an_event_stays_ahead},
            {"follows_a_known_end", t_phase_follows_a_known_end},
            {"without_an_end_lasts_a_day", t_phase_without_an_end_lasts_a_day},
            {"without_a_start_or_a_clock_is_ahead", t_phase_without_a_start_or_a_clock_is_ahead})
