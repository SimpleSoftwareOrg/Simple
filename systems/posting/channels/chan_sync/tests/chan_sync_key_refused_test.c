#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { ONE = 1, LOOK_EVERY_S = 600, LIMIT_S = 21600, DAY_S = 86400 };

static void refused_open(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_set_gap(ONE, 0));
    CHECK(test, bench_set_switch(ONE, 1));
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
}

static uint32_t refused_leaves(ctest_t *test) {
    outcall_want want = {0};
    CHECK(test, bench_tick_or_idle(0));
    if (bench_count_kind(CHANNELS_OUTCALL_WANT) == 0) return 0;
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK(test, bench_leaves(ONE));
    return want.call;
}

static void refused_stops(ctest_t *test) {
    const channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_NOT_SENT};
    const uint32_t call = refused_leaves(test);
    const uint8_t service = chan_sync_channel_of(chan_sync_bench_book(), ONE)->service;
    outcall_done done = bench_make_done(call, service, CHANNELS_OP_SEND, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK(test, call != 0);
    done.http_status = 0;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 1);
}

static bool refused_seen(uint8_t state, uint8_t held) {
    const channels_store_seen event = {.at_utc = 1, .state = state, .held = {CHANNELS_STORE_KEY_THERE * (held != 0), held}};
    return chan_sync_bench_step(CHANNELS_STORE_SEEN, &event, sizeof event);
}

static void refused_then_repaired(ctest_t *test, uint8_t state, uint8_t held) {
    refused_open(test);
    CHECK(test, refused_seen(state, held));
    refused_stops(test);
    for (uint32_t look = 0; look < 3; look++) {
        CHECK(test, refused_seen(state, held));
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0);
        CHECK_EQ_U64(test, refused_leaves(test), 0);
        CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), ONE).reason, CHAN_WAIT_HALTED);
    }
    CHECK(test, refused_seen(CHANNELS_STORE_LOCKED, 0));
    CHECK(test, refused_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE));
    CHECK(test, refused_leaves(test) != 0);
}

static void t_a_refused_right_alerts_once_and_its_repair_frees_the_channel(ctest_t *test) {
    refused_then_repaired(test, CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_REFUSED);
    refused_then_repaired(test, CHANNELS_STORE_REFUSES, CHANNELS_STORE_KEY_NOT_KNOWN);
}

static void t_a_missing_key_that_comes_frees_the_channel(ctest_t *test) {
    refused_then_repaired(test, CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_MISSING);
    refused_then_repaired(test, CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_UNUSABLE);
}

static void t_one_of_two_missing_keys_gives_one_try_and_a_new_alert(ctest_t *test) {
    const channels_store_seen both = {.at_utc = 1, .state = CHANNELS_STORE_OPEN, .held = {CHANNELS_STORE_KEY_MISSING, CHANNELS_STORE_KEY_MISSING}};
    channels_store_seen one = both;
    one.held[1] = CHANNELS_STORE_KEY_THERE;
    refused_open(test);
    CHECK(test, chan_sync_bench_step(CHANNELS_STORE_SEEN, &both, sizeof both));
    refused_stops(test);
    CHECK(test, chan_sync_bench_step(CHANNELS_STORE_SEEN, &one, sizeof one));
    refused_stops(test);
    CHECK(test, chan_sync_bench_step(CHANNELS_STORE_SEEN, &one, sizeof one));
    CHECK_EQ_U64(test, refused_leaves(test), 0);
}

static void t_only_its_own_key_frees_a_channel(ctest_t *test) {
    const editorial_channel_account test_bot = {.channel = ONE, .account = EDITORIAL_ACCOUNT_TEST};
    const channels_store_seen none = {.at_utc = 1, .state = CHANNELS_STORE_OPEN, .held = {CHANNELS_STORE_KEY_MISSING, CHANNELS_STORE_KEY_MISSING}};
    channels_store_seen seen = none;
    refused_open(test);
    CHECK(test, chan_sync_bench_step(BENCH_ACCOUNT_KIND, &test_bot, sizeof test_bot));
    CHECK(test, chan_sync_bench_step(CHANNELS_STORE_SEEN, &none, sizeof none));
    refused_stops(test);
    CHECK(test, chan_sync_stop_ends_with_its_key(chan_sync_bench_book(), ONE));
    seen.held[1] = CHANNELS_STORE_KEY_THERE;
    CHECK(test, chan_sync_bench_step(CHANNELS_STORE_SEEN, &seen, sizeof seen));
    CHECK_EQ_U64(test, refused_leaves(test), 0);
    seen.held[0] = CHANNELS_STORE_KEY_THERE;
    CHECK(test, chan_sync_bench_step(CHANNELS_STORE_SEEN, &seen, sizeof seen));
    CHECK(test, refused_leaves(test) != 0);
}

static void t_a_channel_without_a_key_in_the_store_waits_for_a_person(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(ONE, CHANNELS_SERVICE_BROADCAST, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(ONE, 1));
    CHECK(test, bench_queue_pub(1, ONE, EDITORIAL_MODE_API));
    CHECK(test, refused_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_MISSING));
    refused_stops(test);
    CHECK(test, !chan_sync_stop_ends_with_its_key(chan_sync_bench_book(), ONE));
    CHECK(test, refused_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE));
    CHECK_EQ_U64(test, refused_leaves(test), 0);
}

static void refused_stays(ctest_t *test, chan_sync_wait_reason reason) {
    CHECK(test, refused_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_MISSING));
    CHECK(test, refused_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE));
    CHECK_EQ_U64(test, refused_leaves(test), 0);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), ONE).reason, reason);
}

static void t_a_stop_for_another_reason_stays(ctest_t *test) {
    refused_open(test);
    outcall_done done = bench_make_done(refused_leaves(test), ONE, CHANNELS_OP_SEND, OUTCALL_OUTCOME_UNAUTHORIZED);
    done.http_status = 401;
    CHECK(test, bench_answer(&done));
    refused_stays(test, CHAN_WAIT_HALTED);
    refused_open(test);
    refused_stops(test);
    CHECK(test, bench_set_switch(ONE, 0));
    CHECK(test, refused_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_MISSING));
    CHECK(test, refused_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE));
    CHECK_EQ_U64(test, refused_leaves(test), 0);
}

static void t_without_a_look_a_missing_key_waits_for_a_person(ctest_t *test) {
    refused_open(test);
    refused_stops(test);
    CHECK(test, refused_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE));
    CHECK_EQ_U64(test, refused_leaves(test), 0);
}

static void t_a_late_post_is_told_although_every_look_says_locked(ctest_t *test) {
    uint32_t passed_s = 0;
    channels_ended ended = {0};
    refused_open(test);
    CHECK(test, bench_store_seen(CHANNELS_STORE_LOCKED));
    while (passed_s < DAY_S && !bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended)) {
        CHECK(test, bench_store_seen(CHANNELS_STORE_LOCKED));
        CHECK(test, bench_tick_or_idle(LOOK_EVERY_S - 1));
        passed_s += LOOK_EVERY_S;
    }
    CHECK(test, passed_s >= LIMIT_S && passed_s <= LIMIT_S + 2 * LOOK_EVERY_S);
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), ONE).total, 0);
}

CTEST_SUITE("chan_sync_key_refused",
            {"a_refused_right_alerts_once_and_its_repair_frees_the_channel", t_a_refused_right_alerts_once_and_its_repair_frees_the_channel},
            {"a_missing_key_that_comes_frees_the_channel", t_a_missing_key_that_comes_frees_the_channel},
            {"one_of_two_missing_keys_gives_one_try_and_a_new_alert", t_one_of_two_missing_keys_gives_one_try_and_a_new_alert},
            {"only_its_own_key_frees_a_channel", t_only_its_own_key_frees_a_channel},
            {"a_channel_without_a_key_in_the_store_waits_for_a_person", t_a_channel_without_a_key_in_the_store_waits_for_a_person},
            {"a_stop_for_another_reason_stays", t_a_stop_for_another_reason_stays},
            {"without_a_look_a_missing_key_waits_for_a_person", t_without_a_look_a_missing_key_waits_for_a_person},
            {"a_late_post_is_told_although_every_look_says_locked", t_a_late_post_is_told_although_every_look_says_locked})
