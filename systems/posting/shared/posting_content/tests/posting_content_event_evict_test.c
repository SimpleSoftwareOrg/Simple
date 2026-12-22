#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"

static const int64_t PC_EVICT_NOW_S = 1800000000;
static const int64_t PC_EVICT_PAST_S = 1799999000;
static const int64_t PC_EVICT_AHEAD_S = 1800001000;

static posting_content_state pc_evict_state;
static posting_content_state pc_evict_other;

static void pc_evict_fold(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = time_us};
    const ev_selector *selector = &posting_content_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&pc_evict_state, &head, payload);
    }
}

static void pc_evict_id(uint8_t out[16], uint32_t number) {
    memset(out, 0, 16);
    out[0] = 0xE1u;
    out[14] = (uint8_t)((number >> 8) & 0xFFu);
    out[15] = (uint8_t)(number & 0xFFu);
}

static void pc_evict_put_at(uint32_t number, int64_t end_utc, int64_t time_us) {
    calendar_event_set event = {.start_utc = INT64_MIN, .end_utc = end_utc, .brand = 1, .status = 1};
    pc_evict_id(event.event_id, number);
    pc_evict_fold(POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event, time_us);
}

static void pc_evict_put(uint32_t number, int64_t end_utc) {
    pc_evict_put_at(number, end_utc, PC_EVICT_NOW_S * 1000000);
}

static void pc_evict_name(uint32_t number) {
    unsigned char room[sizeof(calendar_put_name) + 4];
    calendar_put_name event = {.text_bytes = 4};
    pc_evict_id(event.event_id, number);
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, "Four", 4);
    pc_evict_fold(POSTING_FOREIGN_CALENDAR_EVENT_NAMED, room, sizeof room, PC_EVICT_NOW_S * 1000000);
}

static void pc_evict_post(uint32_t event_number) {
    editorial_post_drafted event = {.revision = 1, .channel = 1, .brand = 1, .lang = {'e', 'n'}, .origin = 1};
    pc_evict_id(event.event_id, event_number);
    pc_evict_id(event.post_id, event_number);
    event.post_id[0] = 0xA1u;
    pc_evict_fold(EDITORIAL_POST_DRAFTED, &event, sizeof event, PC_EVICT_NOW_S * 1000000);
}

static bool pc_evict_holds(uint32_t number) {
    uint8_t event_id[16];
    pc_evict_id(event_id, number);
    for (uint32_t index = 0; index < 64; index++) {
        if (pc_evict_state.events[index].used == 0) continue;
        if (memcmp(pc_evict_state.events[index].event_id, event_id, 16) == 0) return true;
    }
    return false;
}

static uint32_t pc_evict_held(uint32_t first, uint32_t last) {
    uint32_t held = 0;
    for (uint32_t number = first; number <= last; number++) {
        if (pc_evict_holds(number)) held += 1u;
    }
    return held;
}

static void pc_evict_fill(int64_t first_end_utc) {
    memset(&pc_evict_state, 0, sizeof pc_evict_state);
    for (uint32_t number = 64; number >= 1; number--) pc_evict_put(number, first_end_utc + number);
}

static void t_pc_evict_upcoming_event_replaces_earliest_ended(ctest_t *test) {
    pc_evict_fill(PC_EVICT_PAST_S);
    pc_evict_put(65, PC_EVICT_AHEAD_S);
    CHECK(test, !pc_evict_holds(1));
    CHECK_EQ_U64(test, pc_evict_held(2, 65), 64);
    CHECK_EQ_U64(test, pc_evict_state.events_dropped, 0);
}

static void t_pc_evict_ended_event_leaves_upcoming_ones(ctest_t *test) {
    pc_evict_fill(PC_EVICT_AHEAD_S);
    pc_evict_other = pc_evict_state;
    pc_evict_put(65, PC_EVICT_PAST_S);
    pc_evict_name(65);
    pc_evict_other.events_dropped = 2;
    pc_evict_other.times = pc_evict_state.times;
    CHECK_EQ_I64(test, memcmp(&pc_evict_state, &pc_evict_other, sizeof pc_evict_state), 0);
}

static void t_pc_evict_upcoming_event_replaces_oldest_arrival_when_none_ended(ctest_t *test) {
    pc_evict_fill(PC_EVICT_AHEAD_S);
    pc_evict_put(65, PC_EVICT_AHEAD_S);
    CHECK(test, !pc_evict_holds(64));
    CHECK_EQ_U64(test, pc_evict_held(1, 63), 63);
    CHECK(test, pc_evict_holds(65));
}

static void t_pc_evict_referenced_ended_event_goes_after_the_others(ctest_t *test) {
    pc_evict_fill(PC_EVICT_PAST_S);
    pc_evict_post(1);
    pc_evict_put(65, PC_EVICT_AHEAD_S);
    CHECK(test, pc_evict_holds(1));
    CHECK(test, !pc_evict_holds(2));
    CHECK(test, pc_evict_holds(65));
}

static void t_pc_evict_all_ended_events_referenced_frees_earliest(ctest_t *test) {
    pc_evict_fill(PC_EVICT_PAST_S);
    for (uint32_t number = 1; number <= 64; number++) pc_evict_post(number);
    pc_evict_put(65, PC_EVICT_AHEAD_S);
    CHECK(test, !pc_evict_holds(1));
    CHECK_EQ_U64(test, pc_evict_held(2, 65), 64);
    CHECK_EQ_U64(test, pc_evict_state.events_dropped, 0);
}

static void t_pc_evict_all_upcoming_events_referenced_drops_and_counts(ctest_t *test) {
    pc_evict_fill(PC_EVICT_AHEAD_S);
    for (uint32_t number = 1; number <= 64; number++) pc_evict_post(number);
    pc_evict_put(65, PC_EVICT_AHEAD_S);
    CHECK_EQ_U64(test, pc_evict_held(1, 64), 64);
    CHECK_EQ_U64(test, pc_evict_state.events_dropped, 1);
}

static void t_pc_evict_equal_end_frees_lowest_event_id(ctest_t *test) {
    memset(&pc_evict_state, 0, sizeof pc_evict_state);
    for (uint32_t number = 64; number >= 1; number--) pc_evict_put(number, PC_EVICT_PAST_S);
    pc_evict_put(65, PC_EVICT_AHEAD_S);
    CHECK(test, !pc_evict_holds(1));
    CHECK_EQ_U64(test, pc_evict_held(2, 65), 64);
}

static void t_pc_evict_event_ending_at_fold_time_stays(ctest_t *test) {
    pc_evict_fill(PC_EVICT_AHEAD_S);
    pc_evict_put(1, PC_EVICT_NOW_S);
    pc_evict_put(65, PC_EVICT_PAST_S);
    CHECK(test, pc_evict_holds(1));
    CHECK(test, !pc_evict_holds(65));
    pc_evict_put_at(65, PC_EVICT_AHEAD_S, (PC_EVICT_NOW_S + 1) * 1000000);
    CHECK(test, !pc_evict_holds(1));
    CHECK_EQ_U64(test, pc_evict_held(2, 65), 64);
}

static void t_pc_evict_extreme_times(ctest_t *test) {
    pc_evict_fill(PC_EVICT_PAST_S);
    pc_evict_put(1, INT64_MAX);
    pc_evict_put(40, INT64_MIN + 1);
    pc_evict_put(65, INT64_MAX);
    CHECK(test, !pc_evict_holds(40));
    CHECK(test, pc_evict_holds(1));
    pc_evict_put_at(66, INT64_MIN + 1, INT64_MIN);
    CHECK(test, !pc_evict_holds(66));
    pc_evict_put_at(66, INT64_MAX, INT64_MAX);
    CHECK(test, pc_evict_holds(66));
    CHECK(test, !pc_evict_holds(2));
}

static void t_pc_evict_event_without_core_counts_as_oldest(ctest_t *test) {
    pc_evict_fill(INT64_MIN);
    pc_evict_name(65);
    CHECK(test, !pc_evict_holds(1));
    pc_evict_put(66, PC_EVICT_AHEAD_S);
    CHECK(test, !pc_evict_holds(65));
    CHECK_EQ_U64(test, pc_evict_held(2, 64), 63);
}

static void t_pc_evict_never_happens_with_a_free_slot(ctest_t *test) {
    memset(&pc_evict_state, 0, sizeof pc_evict_state);
    for (uint32_t number = 1; number <= 63; number++) pc_evict_put(number, PC_EVICT_PAST_S);
    pc_evict_put(64, PC_EVICT_AHEAD_S);
    for (uint32_t slot = 0; slot < 64; slot++) {
        CHECK_EQ_U64(test, pc_evict_state.events[slot].event_id[15], slot + 1u);
    }
}

static void pc_evict_history(void) {
    memset(&pc_evict_state, 0, sizeof pc_evict_state);
    for (uint32_t number = 1; number <= 210; number++) {
        uint32_t mixed = (number * 37u) % 211u;
        pc_evict_put(mixed, PC_EVICT_NOW_S + ((int64_t)mixed - 201) * 86400 + 3600);
        if (number % 5u == 0) pc_evict_name(number);
        if (number % 7u == 0) pc_evict_post(number);
    }
}

static void t_pc_evict_history_folded_twice_gives_equal_states(ctest_t *test) {
    pc_evict_history();
    pc_evict_other = pc_evict_state;
    pc_evict_history();
    CHECK_EQ_I64(test, memcmp(&pc_evict_state, &pc_evict_other, sizeof pc_evict_state), 0);
    CHECK_EQ_U64(test, pc_evict_held(201, 210), 10);
}

CTEST_SUITE("posting_content_event_evict",
            {"upcoming_event_replaces_earliest_ended", t_pc_evict_upcoming_event_replaces_earliest_ended},
            {"ended_event_leaves_upcoming_ones", t_pc_evict_ended_event_leaves_upcoming_ones},
            {"upcoming_event_replaces_oldest_arrival_when_none_ended",
             t_pc_evict_upcoming_event_replaces_oldest_arrival_when_none_ended},
            {"referenced_ended_event_goes_after_the_others", t_pc_evict_referenced_ended_event_goes_after_the_others},
            {"all_ended_events_referenced_frees_earliest", t_pc_evict_all_ended_events_referenced_frees_earliest},
            {"all_upcoming_events_referenced_drops_and_counts",
             t_pc_evict_all_upcoming_events_referenced_drops_and_counts},
            {"equal_end_frees_lowest_event_id", t_pc_evict_equal_end_frees_lowest_event_id},
            {"event_ending_at_fold_time_stays", t_pc_evict_event_ending_at_fold_time_stays},
            {"extreme_times", t_pc_evict_extreme_times},
            {"event_without_core_counts_as_oldest", t_pc_evict_event_without_core_counts_as_oldest},
            {"never_happens_with_a_free_slot", t_pc_evict_never_happens_with_a_free_slot},
            {"history_folded_twice_gives_equal_states", t_pc_evict_history_folded_twice_gives_equal_states})
