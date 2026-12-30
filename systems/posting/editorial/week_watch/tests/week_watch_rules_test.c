#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_watch/week_watch.h"

enum {
    WEEK_RULES_NOW_S = 1800230400,
    WEEK_RULES_HOUR_S = 3600,
    WEEK_RULES_PUBLISHED = 1,
    WEEK_RULES_COMPLETED = 2
};

static const int64_t WEEK_RULES_NOW_US = INT64_C(1800230400) * 1000000;

static week_watch_state week_rules_state;
static uint64_t week_rules_source;

static void week_rules_id(uint16_t num, uint8_t out[WEEK_WATCH_ID_BYTES]) {
    memset(out, 0, WEEK_WATCH_ID_BYTES);
    out[0] = (uint8_t)(num & UINT8_MAX);
    out[1] = (uint8_t)(num >> 8);
}

static void week_rules_core(uint16_t num, int64_t start_utc, int64_t end_utc, uint8_t status) {
    week_watch_event core = {.start_utc = start_utc, .end_utc = end_utc, .status = status, .brand = 1u};
    week_rules_id(num, core.event_id);
    week_rules_source += 1u;
    posting_event_fact fact = {.event_id = core.event_id, .source_seq = week_rules_source,
                               .time_us = WEEK_RULES_NOW_US, .end_utc = end_utc, .kind = POSTING_EVENT_CORE};
    week_watch_event_core(&week_rules_state, &fact, &core);
}

static void week_rules_name(uint16_t num, const char *name, uint32_t len) {
    uint8_t event_id[WEEK_WATCH_ID_BYTES];
    week_rules_id(num, event_id);
    week_rules_source += 1u;
    posting_event_fact fact = {.event_id = event_id, .source_seq = week_rules_source,
                               .time_us = WEEK_RULES_NOW_US, .kind = POSTING_EVENT_NAME};
    week_watch_event_name(&week_rules_state, &fact, name, len);
}

static void week_rules_remove(uint16_t num) {
    uint8_t event_id[WEEK_WATCH_ID_BYTES];
    week_rules_id(num, event_id);
    week_rules_source += 1u;
    posting_event_fact fact = {.event_id = event_id, .source_seq = week_rules_source,
                               .time_us = WEEK_RULES_NOW_US, .kind = POSTING_EVENT_REMOVED};
    week_watch_event_removed(&week_rules_state, &fact);
}

static const week_watch_event *week_rules_find(uint16_t num) {
    uint8_t event_id[WEEK_WATCH_ID_BYTES];
    week_rules_id(num, event_id);
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        const week_watch_event *event = &week_rules_state.events[index];
        if (event->has_core == 0u && event->name_len == 0u) continue;
        if (memcmp(event->event_id, event_id, WEEK_WATCH_ID_BYTES) == 0) return event;
    }
    return NULL;
}

static bool week_rules_gone(uint16_t num) {
    uint8_t event_id[WEEK_WATCH_ID_BYTES];
    week_rules_id(num, event_id);
    for (uint32_t index = 0; index < WEEK_WATCH_GONE; index++) {
        if (memcmp(week_rules_state.gone[index], event_id, WEEK_WATCH_ID_BYTES) == 0) return true;
    }
    return false;
}

static void week_rules_reset(void) {
    memset(&week_rules_state, 0, sizeof week_rules_state);
    week_rules_source = 0u;
}

static void week_rules_fill_coming(uint32_t first, uint32_t count) {
    for (uint32_t offset = 0; offset < count; offset++) {
        uint16_t num = (uint16_t)(first + offset);
        int64_t start_utc = (int64_t)WEEK_RULES_NOW_S + (int64_t)(offset + 1u) * WEEK_RULES_HOUR_S;
        week_rules_core(num, start_utc, start_utc + WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    }
}

static void t_a_removal_older_than_the_newest_core_leaves_the_event(ctest_t *test) {
    week_rules_reset();
    week_rules_source = 9u;
    week_rules_core(1u, (int64_t)WEEK_RULES_NOW_S + WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S + 2 * WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    week_rules_source = 11u;
    week_rules_core(1u, (int64_t)WEEK_RULES_NOW_S + 3 * WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S + 4 * WEEK_RULES_HOUR_S, WEEK_RULES_COMPLETED);
    week_rules_source = 10u;
    week_rules_remove(1u);
    const week_watch_event *held = week_rules_find(1u);
    CHECK(test, held != NULL);
    if (held != NULL) {
        CHECK_EQ_I64(test, held->start_utc, (int64_t)WEEK_RULES_NOW_S + 3 * WEEK_RULES_HOUR_S);
        CHECK_EQ_U64(test, held->status, WEEK_RULES_COMPLETED);
    }
    CHECK(test, !week_rules_gone(1u));
    week_rules_source = 12u;
    week_rules_remove(1u);
    CHECK(test, week_rules_find(1u) == NULL);
    CHECK(test, week_rules_gone(1u));
}

static void t_a_newer_core_brings_a_removed_event_back(ctest_t *test) {
    week_rules_reset();
    week_rules_source = 4u;
    week_rules_core(1u, (int64_t)WEEK_RULES_NOW_S + WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S + 2 * WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    week_rules_source = 5u;
    week_rules_remove(1u);
    CHECK(test, week_rules_find(1u) == NULL);
    CHECK(test, week_rules_gone(1u));
    week_rules_source = 6u;
    week_rules_core(1u, (int64_t)WEEK_RULES_NOW_S + 5 * WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S + 6 * WEEK_RULES_HOUR_S, WEEK_RULES_COMPLETED);
    const week_watch_event *held = week_rules_find(1u);
    CHECK(test, held != NULL);
    if (held != NULL) {
        CHECK_EQ_U64(test, held->has_core, 1u);
        CHECK_EQ_I64(test, held->start_utc, (int64_t)WEEK_RULES_NOW_S + 5 * WEEK_RULES_HOUR_S);
        CHECK_EQ_U64(test, held->status, WEEK_RULES_COMPLETED);
    }
    CHECK(test, !week_rules_gone(1u));
    if (held != NULL) CHECK(test, posting_event_times_holds(&week_rules_state.times, held->event_id, POSTING_EVENT_CORE));
}

static void t_a_late_removal_leaves_the_newer_name(ctest_t *test) {
    week_rules_reset();
    week_rules_core(1u, (int64_t)WEEK_RULES_NOW_S + WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S + 2 * WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    week_rules_source = 7u;
    week_rules_name(1u, "New Name", 8u);
    week_rules_source = 4u;
    week_rules_remove(1u);
    CHECK(test, week_rules_gone(1u));
    week_rules_source = 9u;
    week_rules_core(1u, (int64_t)WEEK_RULES_NOW_S + 3 * WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S + 4 * WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    const week_watch_event *held = week_rules_find(1u);
    CHECK(test, held != NULL);
    if (held != NULL) CHECK_EQ_MEM(test, held->name, held->name_len, "New Name", 8u);
    week_rules_source = 19u;
    week_rules_remove(1u);
    CHECK(test, week_rules_find(1u) == NULL);
}

static void t_a_bad_core_is_not_taken(ctest_t *test) {
    uint8_t bad_id[WEEK_WATCH_ID_BYTES];
    uint8_t zero_id[WEEK_WATCH_ID_BYTES] = {0};
    week_rules_reset();
    week_rules_core(1u, (int64_t)WEEK_RULES_NOW_S + WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S + WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    week_rules_id(1u, bad_id);
    CHECK(test, week_rules_find(1u) == NULL);
    CHECK(test, !posting_event_times_holds(&week_rules_state.times, bad_id, POSTING_EVENT_CORE));
    week_rules_core(2u, (int64_t)WEEK_RULES_NOW_S + 2 * WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S + WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    CHECK(test, week_rules_find(2u) == NULL);
    week_rules_core(0u, (int64_t)WEEK_RULES_NOW_S + WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S + 2 * WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    CHECK(test, week_rules_find(0u) == NULL);
    CHECK(test, !posting_event_times_holds(&week_rules_state.times, zero_id, POSTING_EVENT_CORE));
    week_rules_core(3u, (int64_t)WEEK_RULES_NOW_S + WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S + WEEK_RULES_HOUR_S + 1, WEEK_RULES_PUBLISHED);
    CHECK(test, week_rules_find(3u) != NULL);
}

static void t_a_name_of_56_bytes_fits_and_57_does_not(ctest_t *test) {
    char name[57];
    uint8_t zero_id[WEEK_WATCH_ID_BYTES] = {0};
    memset(name, 'a', sizeof name);
    week_rules_reset();
    week_rules_core(1u, (int64_t)WEEK_RULES_NOW_S + WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S + 2 * WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    week_rules_name(0u, name, 3u);
    CHECK(test, !posting_event_times_holds(&week_rules_state.times, zero_id, POSTING_EVENT_NAME));
    week_rules_name(1u, name, 57u);
    const week_watch_event *held = week_rules_find(1u);
    CHECK(test, held != NULL);
    if (held != NULL) CHECK_EQ_U64(test, held->name_len, 0u);
    week_rules_name(1u, name, 56u);
    held = week_rules_find(1u);
    CHECK(test, held != NULL);
    if (held != NULL) {
        CHECK_EQ_U64(test, held->name_len, 56u);
        CHECK_EQ_MEM(test, held->name, held->name_len, name, 56u);
    }
    week_rules_name(1u, name, 57u);
    held = week_rules_find(1u);
    CHECK(test, held != NULL);
    if (held != NULL) CHECK_EQ_U64(test, held->name_len, 56u);
}

static void t_the_nearest_coming_event_survives_a_full_table(ctest_t *test) {
    week_rules_reset();
    week_rules_fill_coming(1u, WEEK_WATCH_EVENTS);
    CHECK(test, week_rules_find(1u) != NULL);
    CHECK(test, week_rules_find(WEEK_WATCH_EVENTS) != NULL);
    int64_t start_utc = (int64_t)WEEK_RULES_NOW_S + 10 * WEEK_RULES_HOUR_S + 1800;
    week_rules_core(WEEK_WATCH_EVENTS + 1, start_utc, start_utc + WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    CHECK(test, week_rules_find(1u) != NULL);
    CHECK(test, week_rules_find(WEEK_WATCH_EVENTS + 1) != NULL);
    CHECK(test, week_rules_find(WEEK_WATCH_EVENTS) == NULL);
}

static void t_an_over_event_is_evicted_first_and_the_longest_over_first(ctest_t *test) {
    week_rules_reset();
    week_rules_core(1u, (int64_t)WEEK_RULES_NOW_S - 10 * WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S - WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    week_rules_core(2u, (int64_t)WEEK_RULES_NOW_S - 5 * WEEK_RULES_HOUR_S,
                    (int64_t)WEEK_RULES_NOW_S - 2 * WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    week_rules_fill_coming(3u, WEEK_WATCH_EVENTS - 2u);
    CHECK(test, week_rules_find(1u) != NULL);
    CHECK(test, week_rules_find(2u) != NULL);
    int64_t start_utc = (int64_t)WEEK_RULES_NOW_S + WEEK_RULES_HOUR_S;
    week_rules_core(WEEK_WATCH_EVENTS + 1, start_utc, start_utc + WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    CHECK(test, week_rules_find(2u) == NULL);
    CHECK(test, week_rules_find(1u) != NULL);
    CHECK(test, week_rules_find(WEEK_WATCH_EVENTS + 1) != NULL);
    CHECK(test, week_rules_find(WEEK_WATCH_EVENTS) != NULL);
}

static void t_an_event_without_a_core_loses_its_seat_first(ctest_t *test) {
    week_rules_reset();
    week_rules_fill_coming(1u, WEEK_WATCH_EVENTS - 1u);
    week_rules_name(WEEK_WATCH_EVENTS, "Only a Name", 11u);
    CHECK(test, week_rules_find(WEEK_WATCH_EVENTS) != NULL);
    int64_t start_utc = (int64_t)WEEK_RULES_NOW_S + WEEK_WATCH_EVENTS * WEEK_RULES_HOUR_S;
    week_rules_core(WEEK_WATCH_EVENTS + 1, start_utc, start_utc + WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    CHECK(test, week_rules_find(WEEK_WATCH_EVENTS) == NULL);
    CHECK(test, week_rules_find(WEEK_WATCH_EVENTS + 1) != NULL);
    CHECK(test, week_rules_find(WEEK_WATCH_EVENTS - 1) != NULL);
}

static void t_a_new_farthest_event_gets_no_seat(ctest_t *test) {
    week_rules_reset();
    week_rules_fill_coming(1u, WEEK_WATCH_EVENTS);
    int64_t start_utc = (int64_t)WEEK_RULES_NOW_S + (WEEK_WATCH_EVENTS + 1) * WEEK_RULES_HOUR_S;
    week_rules_core(WEEK_WATCH_EVENTS + 1, start_utc, start_utc + WEEK_RULES_HOUR_S, WEEK_RULES_PUBLISHED);
    CHECK(test, week_rules_find(WEEK_WATCH_EVENTS + 1) == NULL);
    CHECK(test, week_rules_find(1u) != NULL);
    CHECK(test, week_rules_find(WEEK_WATCH_EVENTS) != NULL);
    CHECK_EQ_U64(test, week_rules_state.events_lost, 1u);
}

CTEST_SUITE("week_watch_rules",
            {"a_removal_older_than_the_newest_core_leaves_the_event",
             t_a_removal_older_than_the_newest_core_leaves_the_event},
            {"a_newer_core_brings_a_removed_event_back", t_a_newer_core_brings_a_removed_event_back},
            {"a_late_removal_leaves_the_newer_name", t_a_late_removal_leaves_the_newer_name},
            {"a_bad_core_is_not_taken", t_a_bad_core_is_not_taken},
            {"a_name_of_56_bytes_fits_and_57_does_not", t_a_name_of_56_bytes_fits_and_57_does_not},
            {"the_nearest_coming_event_survives_a_full_table",
             t_the_nearest_coming_event_survives_a_full_table},
            {"an_over_event_is_evicted_first_and_the_longest_over_first",
             t_an_over_event_is_evicted_first_and_the_longest_over_first},
            {"an_event_without_a_core_loses_its_seat_first", t_an_event_without_a_core_loses_its_seat_first},
            {"a_new_farthest_event_gets_no_seat", t_a_new_farthest_event_gets_no_seat})
