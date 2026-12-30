#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"

enum {
    SCHEDULE_DAYS_CHANNEL = 1,
    SCHEDULE_DAYS_OTHER = 2,
    SCHEDULE_DAYS_RANDOM = 120,
    SCHEDULE_DAYS_FIRST_DAY = 0,
    SCHEDULE_DAYS_LAST_DAY = 84005
};

static rules_state schedule_days_rules;
static rules_state schedule_days_room;
static rules_state schedule_days_expected;
static posts_state schedule_days_posts;
static publications_book schedule_days_pubs;
static schedule_state schedule_days_schedule;
static posts_entry schedule_days_own;
static size_t schedule_days_touched[PUBLICATIONS_CAP];
static size_t schedule_days_touched_count;

static uint64_t schedule_days_next(uint64_t *state) {
    *state = *state * 6364136223846793005ULL + 1442695040888963407ULL;
    return *state;
}

static int64_t schedule_days_from_low(uint64_t value) {
    uint64_t masked = value & UINT32_MAX;
    int64_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

static uint8_t schedule_days_low8(uint64_t value) {
    uint64_t masked = value & UINT8_MAX;
    uint8_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

static void schedule_days_clear_pubs(void) {
    for (size_t index = 0; index < schedule_days_touched_count; index++) {
        publications_record *record = &schedule_days_pubs.records[schedule_days_touched[index]];
        memset(record, 0, sizeof *record);
    }
    schedule_days_touched_count = 0;
    schedule_days_pubs.count = 0;
}

static void schedule_days_add_pub(int64_t due, uint32_t serial, uint8_t channel, uint8_t state) {
    size_t slot;
    publications_record *record;
    if (schedule_days_pubs.count >= PUBLICATIONS_CAP) return;
    slot = schedule_days_pubs.count;
    record = &schedule_days_pubs.records[slot];
    memset(record, 0, sizeof *record);
    memcpy(record->pub_id, &serial, sizeof serial);
    record->due_utc = due;
    record->channel = channel;
    record->state = state;
    schedule_days_touched[schedule_days_touched_count] = slot;
    schedule_days_touched_count += 1u;
    schedule_days_pubs.count += 1u;
}

static uint32_t schedule_days_add_extremes(uint32_t serial, uint8_t channel) {
    static const int64_t DUES[] = {0, -1, INT64_MIN, INT64_MAX};
    for (uint32_t index = 0; index < 4u; index++) {
        schedule_days_add_pub(DUES[index], serial + index, channel, EDITORIAL_PUB_LIVE_STATE);
    }
    return serial + 4u;
}

static void schedule_days_open(const rules_zone_set *zone, uint8_t channel) {
    rules_state_init(&schedule_days_rules);
    (void)rules_apply_zone(&schedule_days_rules, zone);
    posts_init(&schedule_days_posts);
    schedule_init(&schedule_days_schedule);
    memset(&schedule_days_own, 0, sizeof schedule_days_own);
    schedule_days_own.post_id[0] = 1u;
    schedule_days_own.event_id[0] = 2u;
    schedule_days_own.channel = channel;
    schedule_days_own.revision = 1u;
    schedule_days_own.state = EDITORIAL_POST_APPROVED_STATE;
    schedule_days_clear_pubs();
}

static bool schedule_days_old_in_span(const rules_zone_set *zone, const schedule_choice_span *span, int64_t due) {
    int32_t day = rules_local_day(zone, due);
    return day >= span->first_day && day <= span->last_day;
}

static bool schedule_days_old_book(const schedule_choice_facts *facts, const posts_entry *own,
                                   const schedule_choice_span *span, rules_state *room) {
    uint32_t count = publications_count(facts->pubs);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(facts->pubs, index);
        rules_slot_set slot;
        if (record == NULL || record->channel != own->channel || record->state == EDITORIAL_PUB_FAILED_STATE) {
            continue;
        }
        if (!schedule_days_old_in_span(&room->zone, span, record->due_utc)) continue;
        slot = (rules_slot_set){.due_utc = record->due_utc, .channel = record->channel};
        memcpy(slot.event_id, record->pub_id, EDITORIAL_ID_BYTES);
        if (rules_apply_slot_set(room, &slot) != RULES_OK) return false;
    }
    return true;
}

static void schedule_days_same_room(ctest_t *test, const rules_state *left, const rules_state *right) {
    CHECK_EQ_U64(test, left->scheduled_count, right->scheduled_count);
    for (uint32_t index = 0; index < left->scheduled_count; index++) {
        const rules_slot_record *one = &left->scheduled[index];
        const rules_slot_record *two = &right->scheduled[index];
        CHECK_EQ_U64(test, one->used, two->used);
        CHECK_EQ_U64(test, one->channel, two->channel);
        CHECK_EQ_I64(test, one->due_utc, two->due_utc);
        CHECK_EQ_I64(test, one->local_day, two->local_day);
        CHECK_EQ_MEM(test, one->event_id, EDITORIAL_ID_BYTES, two->event_id, EDITORIAL_ID_BYTES);
    }
}

static void schedule_days_compare(ctest_t *test, int32_t first_day, int32_t last_day, uint8_t channel) {
    schedule_choice_span span = {.first_day = first_day, .last_day = last_day, .channel = channel};
    schedule_choice_facts facts = {.rules = &schedule_days_rules, .posts = &schedule_days_posts,
                                   .pubs = &schedule_days_pubs, .schedule = &schedule_days_schedule,
                                   .room = &schedule_days_room};
    bool expected_ok;
    bool actual_ok;
    schedule_days_expected = schedule_days_rules;
    (void)rules_apply_slot_remove(&schedule_days_expected, schedule_days_own.event_id, channel);
    expected_ok = schedule_days_old_book(&facts, &schedule_days_own, &span, &schedule_days_expected);
    actual_ok = schedule_choice_book_days(&facts, &schedule_days_own, &span);
    CHECK_EQ_U64(test, actual_ok, expected_ok);
    schedule_days_same_room(test, &schedule_days_room, &schedule_days_expected);
}

static void schedule_days_add_edges(int32_t first_day, int32_t last_day, uint8_t channel) {
    int64_t lower_utc = (int64_t)(first_day - 1) * 86400 + 23 * 3600;
    int64_t upper_utc = (int64_t)(last_day + 1) * 86400 + 3600;
    schedule_days_add_pub(lower_utc, 90001u, channel, EDITORIAL_PUB_LIVE_STATE);
    schedule_days_add_pub(upper_utc, 90002u, channel, EDITORIAL_PUB_LIVE_STATE);
}

static uint32_t schedule_days_fill_random(uint64_t seed, int32_t center_day, uint8_t channel) {
    uint64_t state = seed * 7919u + 17u;
    uint32_t serial = 100u;
    for (uint32_t step = 0; step < SCHEDULE_DAYS_RANDOM; step++) {
        int64_t offset_days;
        int64_t offset_seconds;
        int64_t due;
        uint8_t record_state;
        uint8_t record_channel;
        state = schedule_days_next(&state);
        offset_days = schedule_days_from_low(state) % 9 - 4;
        offset_seconds = schedule_days_from_low(state >> 17) % 86400;
        due = (int64_t)center_day * 86400 + offset_days * 86400 + offset_seconds;
        record_state = (schedule_days_low8(state >> 40) % 5u) == 0u ? EDITORIAL_PUB_FAILED_STATE : EDITORIAL_PUB_LIVE_STATE;
        record_channel = (schedule_days_low8(state >> 48) % 4u) == 0u ? SCHEDULE_DAYS_OTHER : channel;
        schedule_days_add_pub(due, serial, record_channel, record_state);
        serial += 1u;
    }
    return serial;
}

static void schedule_days_random_case(ctest_t *test, const rules_zone_set *zone, int32_t day, uint64_t seed) {
    schedule_days_open(zone, SCHEDULE_DAYS_CHANNEL);
    (void)schedule_days_add_extremes(1u, SCHEDULE_DAYS_CHANNEL);
    schedule_days_add_edges(day, day + 2, SCHEDULE_DAYS_CHANNEL);
    (void)schedule_days_fill_random(seed, day, SCHEDULE_DAYS_CHANNEL);
    schedule_days_compare(test, day, day + 2, SCHEDULE_DAYS_CHANNEL);
}

static int32_t schedule_days_day(int32_t year, uint8_t month, uint8_t date) {
    int32_t day = 0;
    (void)rules_day_from_ymd(year, month, date, &day);
    return day;
}

static void t_days_summer_time_and_edges_match_old(ctest_t *test) {
    static const rules_zone_set EAST = {.std_offset_s = 7200, .dst_offset_s = 10800,
                                        .dst_start = {.month = 3, .hour_utc = 1},
                                        .dst_end = {.month = 10, .hour_utc = 1}};
    static const rules_zone_set WEST = {.std_offset_s = -28800, .dst_offset_s = -25200,
                                        .dst_start = {.month = 3, .hour_utc = 9},
                                        .dst_end = {.month = 11, .hour_utc = 8}};
    int32_t spring = schedule_days_day(2026, 3, 29);
    int32_t autumn = schedule_days_day(2026, 10, 25);
    int32_t western = schedule_days_day(2026, 11, 1);
    for (uint64_t seed = 1; seed <= 3; seed++) {
        schedule_days_random_case(test, &EAST, spring, seed);
        schedule_days_random_case(test, &EAST, autumn, seed);
        schedule_days_random_case(test, &WEST, western, seed);
    }
}

static void t_days_extremes_match_old(ctest_t *test) {
    static const rules_zone_set EAST = {.std_offset_s = 7200, .dst_offset_s = 10800,
                                        .dst_start = {.month = 3, .hour_utc = 1},
                                        .dst_end = {.month = 10, .hour_utc = 1}};
    static const rules_zone_set WEST = {.std_offset_s = -28800, .dst_offset_s = -25200,
                                        .dst_start = {.month = 3, .hour_utc = 9},
                                        .dst_end = {.month = 11, .hour_utc = 8}};
    schedule_days_open(&EAST, SCHEDULE_DAYS_CHANNEL);
    (void)schedule_days_add_extremes(1u, SCHEDULE_DAYS_CHANNEL);
    schedule_days_compare(test, SCHEDULE_DAYS_FIRST_DAY, 1, SCHEDULE_DAYS_CHANNEL);
    schedule_days_open(&WEST, SCHEDULE_DAYS_CHANNEL);
    (void)schedule_days_add_extremes(1u, SCHEDULE_DAYS_CHANNEL);
    schedule_days_compare(test, SCHEDULE_DAYS_FIRST_DAY, 1, SCHEDULE_DAYS_CHANNEL);
    schedule_days_open(&EAST, SCHEDULE_DAYS_CHANNEL);
    (void)schedule_days_add_extremes(1u, SCHEDULE_DAYS_CHANNEL);
    schedule_days_compare(test, SCHEDULE_DAYS_LAST_DAY, SCHEDULE_DAYS_LAST_DAY, SCHEDULE_DAYS_CHANNEL);
    schedule_days_open(&WEST, SCHEDULE_DAYS_CHANNEL);
    (void)schedule_days_add_extremes(1u, SCHEDULE_DAYS_CHANNEL);
    schedule_days_compare(test, SCHEDULE_DAYS_LAST_DAY, SCHEDULE_DAYS_LAST_DAY, SCHEDULE_DAYS_CHANNEL);
}

CTEST_SUITE("schedule_days_book",
            {"summer_time_and_edges_match_old", t_days_summer_time_and_edges_match_old},
            {"extremes_match_old", t_days_extremes_match_old})
