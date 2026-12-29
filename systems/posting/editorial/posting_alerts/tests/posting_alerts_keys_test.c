#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

enum {
    KEYS_TEST_TIME = 1800000000,
    KEYS_TEST_REPLAY_ROWS = 1050,
    KEYS_TEST_SPLIT_AT = 525,
    KEYS_TEST_NUM_TEST = 1,
    KEYS_TEST_NUM_LIVE = 2,
    KEYS_TEST_NUM_STAFF = 3
};

static posting_alerts_state keys_test_state;
static posting_alerts_state keys_test_rebuilt;
static channels_key_changed keys_test_log[KEYS_TEST_REPLAY_ROWS];
static int64_t keys_test_times[KEYS_TEST_REPLAY_ROWS];

static bool keys_test_fold(posting_alerts_state *state, const channels_key_changed *event, int64_t time_us) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = CHANNELS_KEY_CHANGED;
    head.len = sizeof *event;
    head.time_us = time_us;
    return posting_alerts_fold(state, &head, event);
}

static channels_key_changed keys_test_event(uint8_t key, uint8_t action, uint32_t change, int64_t at_utc) {
    channels_key_changed event;
    memset(&event, 0, sizeof event);
    event.at_utc = at_utc;
    event.change = change;
    event.key = key;
    event.action = action;
    if (action == CHANNELS_KEY_SET || action == CHANNELS_KEY_BACK) event.person = 1u;
    if (action == CHANNELS_KEY_REMOVED) event.person = 1u;
    if (action == CHANNELS_KEY_SET || action == CHANNELS_KEY_BACK || action == CHANNELS_KEY_RENEWED) {
        event.is_set = 1u;
        event.fingerprint[0] = 0xABu;
    }
    if (action == CHANNELS_KEY_BACK) event.has_previous = 1u;
    return event;
}

static void keys_test_put_state(uint8_t key, posting_alerts_key_state wanted) {
    channels_key_changed event;
    posting_alerts_init(&keys_test_state);
    if (wanted == POSTING_ALERTS_KEY_UNKNOWN) return;
    event = keys_test_event(key, CHANNELS_KEY_SET, 1u, KEYS_TEST_TIME);
    (void)keys_test_fold(&keys_test_state, &event, (int64_t)KEYS_TEST_TIME * 1000000);
    if (wanted == POSTING_ALERTS_KEY_MISSING) {
        event = keys_test_event(key, CHANNELS_KEY_REMOVED, 2u, KEYS_TEST_TIME + 10);
        (void)keys_test_fold(&keys_test_state, &event, (int64_t)(KEYS_TEST_TIME + 10) * 1000000);
    }
}

static channels_key_changed keys_test_found(uint8_t key, uint32_t change, int64_t at_utc, uint8_t is_set) {
    channels_key_changed event = keys_test_event(key, CHANNELS_KEY_FOUND_AT_START, change, at_utc);
    event.is_set = is_set;
    if (is_set != 0u) event.fingerprint[0] = 0xCDu;
    return event;
}

static void keys_test_check_action(ctest_t *test, uint8_t key, posting_alerts_key_state start, uint8_t action) {
    channels_key_changed event = keys_test_event(key, action, 5u, KEYS_TEST_TIME + 100);
    posting_alerts_key_state expected = POSTING_ALERTS_KEY_THERE;
    if (action == CHANNELS_KEY_MISSING_AT_START) {
        event.change = 0u;
        expected = start == POSTING_ALERTS_KEY_UNKNOWN ? POSTING_ALERTS_KEY_UNKNOWN : POSTING_ALERTS_KEY_MISSING;
    } else if (action == CHANNELS_KEY_REMOVED) {
        expected = POSTING_ALERTS_KEY_MISSING;
    }
    keys_test_put_state(key, start);
    CHECK(test, keys_test_fold(&keys_test_state, &event, (int64_t)(KEYS_TEST_TIME + 100) * 1000000));
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, key), expected);
    CHECK_EQ_U64(test, posting_alerts_unapplied(&keys_test_state), 0u);
    CHECK_EQ_U64(test, posting_alerts_active(&keys_test_state), 0u);
}

static void keys_test_check_key(ctest_t *test, uint8_t key) {
    for (uint8_t start = POSTING_ALERTS_KEY_UNKNOWN; start <= POSTING_ALERTS_KEY_MISSING; start++) {
        for (uint8_t action = CHANNELS_KEY_SET; action <= CHANNELS_KEY_ACTION_MAX; action++) {
            if (action == CHANNELS_KEY_FOUND_AT_START) continue;
            keys_test_check_action(test, key, (posting_alerts_key_state)start, action);
        }
    }
}

static void t_every_action_in_every_state_for_live_and_test(ctest_t *test) {
    static const uint8_t keys[] = {KEYS_TEST_NUM_TEST, KEYS_TEST_NUM_LIVE, KEYS_TEST_NUM_STAFF};
    for (size_t key_idx = 0u; key_idx < 3u; key_idx++) {
        keys_test_check_key(test, keys[key_idx]);
    }
}

static void t_found_at_start_sets_or_marks_missing(ctest_t *test) {
    static const uint8_t keys[] = {KEYS_TEST_NUM_TEST, KEYS_TEST_NUM_LIVE};
    for (size_t key_idx = 0u; key_idx < 2u; key_idx++) {
        uint8_t key = keys[key_idx];
        for (uint8_t start = POSTING_ALERTS_KEY_UNKNOWN; start <= POSTING_ALERTS_KEY_MISSING; start++) {
            channels_key_changed event = keys_test_found(key, 5u, KEYS_TEST_TIME + 100, 1u);
            keys_test_put_state(key, (posting_alerts_key_state)start);
            CHECK(test, keys_test_fold(&keys_test_state, &event, 1000000));
            CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, key), POSTING_ALERTS_KEY_THERE);
            event = keys_test_found(key, 6u, KEYS_TEST_TIME + 120, 0u);
            keys_test_put_state(key, (posting_alerts_key_state)start);
            CHECK(test, keys_test_fold(&keys_test_state, &event, 2000000));
            CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, key), POSTING_ALERTS_KEY_MISSING);
        }
    }
}

static void t_late_events_with_lower_change_are_ignored(ctest_t *test) {
    channels_key_changed event;
    posting_alerts_init(&keys_test_state);
    event = keys_test_event(KEYS_TEST_NUM_LIVE, CHANNELS_KEY_SET, 10u, KEYS_TEST_TIME + 100);
    CHECK(test, keys_test_fold(&keys_test_state, &event, 1000000));
    event = keys_test_event(KEYS_TEST_NUM_LIVE, CHANNELS_KEY_REMOVED, 9u, KEYS_TEST_TIME + 100);
    CHECK(test, keys_test_fold(&keys_test_state, &event, 2000000));
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_LIVE), POSTING_ALERTS_KEY_THERE);
    event = keys_test_event(KEYS_TEST_NUM_LIVE, CHANNELS_KEY_REMOVED, 1u, KEYS_TEST_TIME + 99);
    CHECK(test, keys_test_fold(&keys_test_state, &event, 3000000));
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_LIVE), POSTING_ALERTS_KEY_THERE);
    event = keys_test_event(KEYS_TEST_NUM_LIVE, CHANNELS_KEY_REMOVED, 1u, KEYS_TEST_TIME + 101);
    CHECK(test, keys_test_fold(&keys_test_state, &event, 4000000));
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_LIVE), POSTING_ALERTS_KEY_MISSING);
}

static void t_missing_at_start_twice_keeps_state(ctest_t *test) {
    channels_key_changed missing = keys_test_event(KEYS_TEST_NUM_LIVE, CHANNELS_KEY_MISSING_AT_START, 0u, KEYS_TEST_TIME + 50);
    channels_key_changed set_again = keys_test_event(KEYS_TEST_NUM_LIVE, CHANNELS_KEY_SET, 1u, KEYS_TEST_TIME + 10);
    posting_alerts_init(&keys_test_state);
    CHECK(test, keys_test_fold(&keys_test_state, &missing, 1000000));
    CHECK(test, keys_test_fold(&keys_test_state, &missing, 2000000));
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_LIVE), POSTING_ALERTS_KEY_UNKNOWN);
    keys_test_put_state(KEYS_TEST_NUM_LIVE, POSTING_ALERTS_KEY_THERE);
    CHECK(test, keys_test_fold(&keys_test_state, &missing, 3000000));
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_LIVE), POSTING_ALERTS_KEY_MISSING);
    CHECK(test, keys_test_fold(&keys_test_state, &missing, 4000000));
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_LIVE), POSTING_ALERTS_KEY_MISSING);
    CHECK(test, keys_test_fold(&keys_test_state, &set_again, 5000000));
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_LIVE), POSTING_ALERTS_KEY_THERE);
}

static void t_unknown_key_numbers_are_ignored_without_error(ctest_t *test) {
    posting_alerts_init(&keys_test_state);
    for (uint8_t key = 4u; key <= CHANNELS_KEYS_MAX; key++) {
        channels_key_changed event = keys_test_event(key, CHANNELS_KEY_SET, 1u, KEYS_TEST_TIME);
        CHECK(test, keys_test_fold(&keys_test_state, &event, 1000000));
        CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, key), POSTING_ALERTS_KEY_UNKNOWN);
    }
    CHECK_EQ_U64(test, posting_alerts_unapplied(&keys_test_state), 0u);
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, 0u), POSTING_ALERTS_KEY_UNKNOWN);
    CHECK_EQ_U64(test, posting_alerts_key_of(NULL, KEYS_TEST_NUM_LIVE), POSTING_ALERTS_KEY_UNKNOWN);
}

static void t_invalid_events_are_counted_as_unapplied(ctest_t *test) {
    channels_key_changed event = keys_test_event(KEYS_TEST_NUM_LIVE, CHANNELS_KEY_REMOVED, 1u, KEYS_TEST_TIME);
    ev_head short_head = {.kind = CHANNELS_KEY_CHANGED, .len = sizeof event - 1u, .time_us = 1000000};
    posting_alerts_init(&keys_test_state);
    event.is_set = 1u;
    CHECK(test, keys_test_fold(&keys_test_state, &event, 1000000));
    event = keys_test_event(KEYS_TEST_NUM_LIVE, CHANNELS_KEY_SET, 1u, KEYS_TEST_TIME);
    event.person = 0u;
    CHECK(test, keys_test_fold(&keys_test_state, &event, 2000000));
    event = keys_test_event(KEYS_TEST_NUM_LIVE, CHANNELS_KEY_MISSING_AT_START, 1u, KEYS_TEST_TIME);
    CHECK(test, keys_test_fold(&keys_test_state, &event, 3000000));
    event = keys_test_event(0u, CHANNELS_KEY_SET, 1u, KEYS_TEST_TIME);
    CHECK(test, keys_test_fold(&keys_test_state, &event, 4000000));
    event = keys_test_event(KEYS_TEST_NUM_LIVE, CHANNELS_KEY_SET, 1u, KEYS_TEST_TIME);
    event.reserved[0] = 1u;
    CHECK(test, keys_test_fold(&keys_test_state, &event, 5000000));
    CHECK(test, !posting_alerts_fold(&keys_test_state, &short_head, &event));
    CHECK_EQ_U64(test, posting_alerts_unapplied(&keys_test_state), 6u);
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_LIVE), POSTING_ALERTS_KEY_UNKNOWN);
}

static uint32_t keys_test_next(uint32_t *seed) {
    *seed = *seed * 1664525u + 1013904223u;
    return *seed;
}

static void keys_test_fill_log(void) {
    uint32_t seed = 42u;
    for (uint32_t row = 0u; row < KEYS_TEST_REPLAY_ROWS; row++) {
        uint8_t key = (uint8_t)(1u + keys_test_next(&seed) % 4u);
        uint8_t action = (uint8_t)(1u + keys_test_next(&seed) % CHANNELS_KEY_ACTION_MAX);
        uint32_t change = action == CHANNELS_KEY_MISSING_AT_START ? 0u : 1u + (keys_test_next(&seed) % 20u);
        int64_t at_utc = KEYS_TEST_TIME + (int64_t)(keys_test_next(&seed) % 400u);
        keys_test_log[row] = keys_test_event(key, action, change, at_utc);
        if (action == CHANNELS_KEY_FOUND_AT_START) {
            keys_test_log[row].is_set = (uint8_t)(keys_test_next(&seed) % 2u);
            keys_test_log[row].fingerprint[0] = keys_test_log[row].is_set != 0u ? 0x55u : 0u;
        }
        keys_test_times[row] = (int64_t)(KEYS_TEST_TIME + (int64_t)row) * 1000000;
    }
}

static void t_replay_over_1000_rows_with_restart_matches(ctest_t *test) {
    keys_test_fill_log();
    posting_alerts_init(&keys_test_state);
    for (uint32_t row = 0u; row < KEYS_TEST_REPLAY_ROWS; row++) {
        CHECK(test, keys_test_fold(&keys_test_state, &keys_test_log[row], keys_test_times[row]));
        if (row == KEYS_TEST_SPLIT_AT) {
            posting_alerts_init(&keys_test_rebuilt);
            for (uint32_t prior = 0u; prior <= row; prior++) {
                CHECK(test, keys_test_fold(&keys_test_rebuilt, &keys_test_log[prior], keys_test_times[prior]));
            }
            CHECK_EQ_MEM(test, &keys_test_state, sizeof keys_test_state, &keys_test_rebuilt, sizeof keys_test_rebuilt);
        }
    }
    for (uint32_t row = KEYS_TEST_SPLIT_AT + 1u; row < KEYS_TEST_REPLAY_ROWS; row++) {
        CHECK(test, keys_test_fold(&keys_test_rebuilt, &keys_test_log[row], keys_test_times[row]));
    }
    CHECK_EQ_MEM(test, &keys_test_state, sizeof keys_test_state, &keys_test_rebuilt, sizeof keys_test_rebuilt);
    CHECK_EQ_U64(test, posting_alerts_unapplied(&keys_test_state), 0u);
}

static void t_old_zero_key_state_folds_cleanly(ctest_t *test) {
    channels_key_changed event = keys_test_event(KEYS_TEST_NUM_LIVE, CHANNELS_KEY_SET, 1u, KEYS_TEST_TIME);
    posting_alerts_init(&keys_test_state);
    CHECK_EQ_U64(test, sizeof(posting_alerts_state), 551000);
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_TEST), POSTING_ALERTS_KEY_UNKNOWN);
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_LIVE), POSTING_ALERTS_KEY_UNKNOWN);
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_STAFF), POSTING_ALERTS_KEY_UNKNOWN);
    CHECK(test, keys_test_fold(&keys_test_state, &event, 1000000));
    CHECK_EQ_U64(test, posting_alerts_key_of(&keys_test_state, KEYS_TEST_NUM_LIVE), POSTING_ALERTS_KEY_THERE);
}

CTEST_SUITE("posting_alerts_keys",
            {"every_action_in_every_state_for_live_and_test", t_every_action_in_every_state_for_live_and_test},
            {"found_at_start_sets_or_marks_missing", t_found_at_start_sets_or_marks_missing},
            {"late_events_with_lower_change_are_ignored", t_late_events_with_lower_change_are_ignored},
            {"missing_at_start_twice_keeps_state", t_missing_at_start_twice_keeps_state},
            {"unknown_key_numbers_are_ignored_without_error", t_unknown_key_numbers_are_ignored_without_error},
            {"invalid_events_are_counted_as_unapplied", t_invalid_events_are_counted_as_unapplied},
            {"replay_over_1000_rows_with_restart_matches", t_replay_over_1000_rows_with_restart_matches},
            {"old_zero_key_state_folds_cleanly", t_old_zero_key_state_folds_cleanly})
