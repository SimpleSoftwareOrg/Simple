#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_evict_kit.h"

static drafting_state drafting_evict_state;
static drafting_state drafting_evict_before;

static const int64_t DRAFTING_EVICT_PAST_S = (int64_t)DRAFTING_EVICT_NOW_S - 1000;
static const int64_t DRAFTING_EVICT_AHEAD_S = (int64_t)DRAFTING_EVICT_NOW_S + 1000;

static uint32_t drafting_evict_held(uint32_t first, uint32_t last) {
    uint32_t held = 0;
    for (uint32_t number = first; number <= last; number++) {
        if (drafting_evict_holds(&drafting_evict_state, number)) held += 1u;
    }
    return held;
}

static bool drafting_evict_only_counted(void) {
    drafting_evict_before.unapplied += 1u;
    drafting_evict_before.times = drafting_evict_state.times;
    return memcmp(&drafting_evict_before, &drafting_evict_state, sizeof drafting_evict_state) == 0;
}

static void t_evict_upcoming_event_replaces_earliest_ended(ctest_t *test) {
    CHECK(test, drafting_evict_fill(&drafting_evict_state, DRAFTING_EVICT_PAST_S));
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_AHEAD_S));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1));
    CHECK(test, !drafting_evict_holds(&drafting_evict_state, 1));
    CHECK_EQ_U64(test, drafting_evict_held(2, DRAFTING_EVENTS_CAP), DRAFTING_EVENTS_CAP - 1);
    CHECK_EQ_U64(test, drafting_evict_state.event_count, DRAFTING_EVENTS_CAP);
    CHECK_EQ_U64(test, drafting_evict_state.unapplied, 0);
}

static void t_evict_ended_event_leaves_upcoming_ones(ctest_t *test) {
    CHECK(test, drafting_evict_fill(&drafting_evict_state, DRAFTING_EVICT_AHEAD_S));
    drafting_evict_before = drafting_evict_state;
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_PAST_S));
    CHECK(test, drafting_evict_only_counted());
    CHECK_EQ_U64(test, drafting_evict_held(1, DRAFTING_EVENTS_CAP), DRAFTING_EVENTS_CAP);
}

static void drafting_evict_check_post(ctest_t *test, uint8_t post_state, bool stays) {
    CHECK(test, drafting_evict_fill(&drafting_evict_state, DRAFTING_EVICT_PAST_S));
    CHECK(test, drafting_evict_post(&drafting_evict_state, 1, post_state));
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_AHEAD_S));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, 1) == stays);
    CHECK(test, drafting_evict_holds(&drafting_evict_state, 2) != stays);
}

static void t_evict_event_with_open_post_goes_after_the_others(ctest_t *test) {
    drafting_evict_check_post(test, EDITORIAL_POST_DRAFT, true);
    drafting_evict_check_post(test, EDITORIAL_POST_APPROVED_STATE, true);
    drafting_evict_check_post(test, EDITORIAL_POST_SCHEDULED_STATE, true);
}

static void t_evict_event_with_closed_post_is_freed(ctest_t *test) {
    drafting_evict_check_post(test, EDITORIAL_POST_STALE_STATE, false);
    drafting_evict_check_post(test, EDITORIAL_POST_REJECTED_STATE, false);
    drafting_evict_check_post(test, EDITORIAL_POST_WITHDRAWN_STATE, false);
}

static void drafting_evict_fill_with_posts(ctest_t *test, int64_t first_end_utc, uint8_t post_state) {
    CHECK(test, drafting_evict_fill(&drafting_evict_state, first_end_utc));
    for (uint32_t number = 1; number <= DRAFTING_EVENTS_CAP; number++) {
        CHECK(test, drafting_evict_post(&drafting_evict_state, number, post_state));
    }
}

static void drafting_evict_check_all_open(ctest_t *test, uint8_t post_state) {
    drafting_evict_fill_with_posts(test, DRAFTING_EVICT_PAST_S, post_state);
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_AHEAD_S));
    CHECK(test, !drafting_evict_holds(&drafting_evict_state, 1));
    CHECK_EQ_U64(test, drafting_evict_held(2, DRAFTING_EVENTS_CAP + 1), DRAFTING_EVENTS_CAP);
    CHECK_EQ_U64(test, drafting_evict_state.unapplied, 0);
}

static void t_evict_all_ended_events_with_open_posts_frees_earliest(ctest_t *test) {
    drafting_evict_check_all_open(test, EDITORIAL_POST_DRAFT);
    drafting_evict_check_all_open(test, EDITORIAL_POST_APPROVED_STATE);
    drafting_evict_check_all_open(test, EDITORIAL_POST_SCHEDULED_STATE);
}

static void t_evict_all_upcoming_events_with_posts_drops_and_counts(ctest_t *test) {
    drafting_evict_fill_with_posts(test, DRAFTING_EVICT_AHEAD_S, EDITORIAL_POST_SCHEDULED_STATE);
    drafting_evict_before = drafting_evict_state;
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_AHEAD_S));
    CHECK(test, drafting_evict_only_counted());
}

static void t_evict_equal_end_frees_lowest_event_id(ctest_t *test) {
    drafting_init(&drafting_evict_state);
    for (uint32_t number = DRAFTING_EVENTS_CAP; number >= 1; number--) {
        CHECK(test, drafting_evict_put_now(&drafting_evict_state, number, DRAFTING_EVICT_PAST_S));
    }
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_AHEAD_S));
    CHECK(test, !drafting_evict_holds(&drafting_evict_state, 1));
    CHECK_EQ_U64(test, drafting_evict_held(2, DRAFTING_EVENTS_CAP + 1), DRAFTING_EVENTS_CAP);
}

static void t_evict_event_ending_at_fold_time_stays(ctest_t *test) {
    int64_t next_second_us = ((int64_t)DRAFTING_EVICT_NOW_S + 1) * 1000000;
    CHECK(test, drafting_evict_fill(&drafting_evict_state, DRAFTING_EVICT_AHEAD_S));
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, 1, DRAFTING_EVICT_NOW_S));
    drafting_evict_before = drafting_evict_state;
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_AHEAD_S));
    CHECK(test, drafting_evict_only_counted());
    CHECK(test, drafting_evict_put(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_AHEAD_S, next_second_us));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1));
    CHECK(test, !drafting_evict_holds(&drafting_evict_state, 1));
}

static void drafting_evict_check_least_end(ctest_t *test) {
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP + 2, INT64_MIN));
    CHECK(test, !drafting_evict_holds(&drafting_evict_state, DRAFTING_EVENTS_CAP + 2));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, 2));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, 1));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1));
}

static void t_evict_extreme_event_times(ctest_t *test) {
    CHECK(test, drafting_evict_fill(&drafting_evict_state, DRAFTING_EVICT_PAST_S));
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, 40, INT64_MIN));
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, 1, INT64_MAX));
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, INT64_MAX));
    CHECK(test, !drafting_evict_holds(&drafting_evict_state, 40));
    drafting_evict_check_least_end(test);
}

static void t_evict_extreme_fold_times(ctest_t *test) {
    CHECK(test, drafting_evict_fill(&drafting_evict_state, DRAFTING_EVICT_PAST_S));
    CHECK(test, drafting_evict_put(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_AHEAD_S, INT64_MIN));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1));
    CHECK_EQ_U64(test, drafting_evict_held(2, DRAFTING_EVENTS_CAP), DRAFTING_EVENTS_CAP - 1);
    CHECK(test, drafting_evict_put(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_AHEAD_S, INT64_MAX));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1));
    CHECK(test, !drafting_evict_holds(&drafting_evict_state, 1));
}

static void drafting_evict_fill_two_without_core(ctest_t *test) {
    drafting_init(&drafting_evict_state);
    for (uint32_t number = 1; number <= DRAFTING_EVENTS_CAP - 2; number++) {
        CHECK(test, drafting_evict_put_now(&drafting_evict_state, number, INT64_MIN));
    }
    CHECK(test, drafting_evict_name(&drafting_evict_state, DRAFTING_EVENTS_CAP, 4));
    CHECK(test, drafting_evict_name(&drafting_evict_state, DRAFTING_EVENTS_CAP - 1, 4));
}

static void t_evict_event_without_core_counts_as_oldest(ctest_t *test) {
    drafting_evict_fill_two_without_core(test);
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_AHEAD_S));
    CHECK(test, !drafting_evict_holds(&drafting_evict_state, DRAFTING_EVENTS_CAP - 1));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, DRAFTING_EVENTS_CAP));
}

static void t_evict_event_without_core_and_open_post_goes_later(ctest_t *test) {
    drafting_evict_fill_two_without_core(test);
    CHECK(test, drafting_evict_post(&drafting_evict_state, DRAFTING_EVENTS_CAP - 1, EDITORIAL_POST_DRAFT));
    CHECK(test, drafting_evict_post(&drafting_evict_state, DRAFTING_EVENTS_CAP, EDITORIAL_POST_DRAFT));
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, DRAFTING_EVICT_AHEAD_S));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, DRAFTING_EVENTS_CAP - 1));
    CHECK(test, drafting_evict_holds(&drafting_evict_state, DRAFTING_EVENTS_CAP));
    CHECK(test, !drafting_evict_holds(&drafting_evict_state, 1));
}

static void t_evict_refused_record_frees_nothing(ctest_t *test) {
    CHECK(test, drafting_evict_fill(&drafting_evict_state, DRAFTING_EVICT_PAST_S));
    drafting_evict_before = drafting_evict_state;
    CHECK(test, drafting_evict_name(&drafting_evict_state, DRAFTING_EVENTS_CAP + 1, 3));
    CHECK(test, drafting_evict_only_counted());
}

static void t_evict_never_happens_with_a_free_slot(ctest_t *test) {
    uint8_t event_id[16];
    drafting_init(&drafting_evict_state);
    for (uint32_t number = 1; number <= DRAFTING_EVENTS_CAP - 1; number++) {
        CHECK(test, drafting_evict_put_now(&drafting_evict_state, number, DRAFTING_EVICT_PAST_S));
    }
    CHECK(test, drafting_evict_put_now(&drafting_evict_state, DRAFTING_EVENTS_CAP, DRAFTING_EVICT_AHEAD_S));
    CHECK_EQ_U64(test, drafting_evict_held(1, DRAFTING_EVENTS_CAP), DRAFTING_EVENTS_CAP);
    for (uint32_t slot = 0; slot < DRAFTING_EVENTS_CAP; slot++) {
        drafting_evict_id(event_id, slot + 1u);
        CHECK_EQ_MEM(test, drafting_evict_state.events[slot].event_id, 16, event_id, 16);
    }
}

CTEST_SUITE("drafting_evict",
            {"upcoming_event_replaces_earliest_ended", t_evict_upcoming_event_replaces_earliest_ended},
            {"ended_event_leaves_upcoming_ones", t_evict_ended_event_leaves_upcoming_ones},
            {"event_with_open_post_goes_after_the_others", t_evict_event_with_open_post_goes_after_the_others},
            {"event_with_closed_post_is_freed", t_evict_event_with_closed_post_is_freed},
            {"all_ended_events_with_open_posts_frees_earliest",
             t_evict_all_ended_events_with_open_posts_frees_earliest},
            {"all_upcoming_events_with_posts_drops_and_counts",
             t_evict_all_upcoming_events_with_posts_drops_and_counts},
            {"equal_end_frees_lowest_event_id", t_evict_equal_end_frees_lowest_event_id},
            {"event_ending_at_fold_time_stays", t_evict_event_ending_at_fold_time_stays},
            {"extreme_event_times", t_evict_extreme_event_times},
            {"extreme_fold_times", t_evict_extreme_fold_times},
            {"event_without_core_counts_as_oldest", t_evict_event_without_core_counts_as_oldest},
            {"event_without_core_and_open_post_goes_later", t_evict_event_without_core_and_open_post_goes_later},
            {"refused_record_frees_nothing", t_evict_refused_record_frees_nothing},
            {"never_happens_with_a_free_slot", t_evict_never_happens_with_a_free_slot})
