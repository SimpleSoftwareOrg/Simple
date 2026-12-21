#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_media/posting_media.h"

static posting_media_quota_state pmedia_test_quota_state;
static posting_media_window pmedia_test_window;
static int64_t pmedia_test_live[POSTING_MEDIA_WINDOW_CAP];

static void pmedia_test_reset_quota(void) {
    memset(&pmedia_test_quota_state, 0, sizeof pmedia_test_quota_state);
    memset(pmedia_test_live, 0, sizeof pmedia_test_live);
}

static void pmedia_test_fill_ring(int64_t now_utc) {
    pmedia_test_reset_quota();
    pmedia_test_quota_state.set = 1;
    pmedia_test_quota_state.total = POSTING_MEDIA_WINDOW_CAP;
    for (size_t index = 0; index < POSTING_MEDIA_WINDOW_CAP; index++) {
        posting_media_quota_record_live(&pmedia_test_quota_state,
                                        now_utc - (int64_t)(POSTING_MEDIA_WINDOW_CAP - index), true);
    }
}

static void pmedia_test_quota_needs_read_boundaries(ctest_t *test) {
    pmedia_test_reset_quota();
    CHECK(test, posting_media_quota_needs_read(&pmedia_test_quota_state, 1000));
    pmedia_test_quota_state.set = 1;
    pmedia_test_quota_state.read_utc = 5000;
    pmedia_test_quota_state.used = 5;
    pmedia_test_quota_state.total = 10;
    CHECK(test, !posting_media_quota_needs_read(&pmedia_test_quota_state, 5000));
    CHECK(test, posting_media_quota_needs_read(&pmedia_test_quota_state, 4999));
    CHECK(test, !posting_media_quota_needs_read(&pmedia_test_quota_state, 8599));
    CHECK(test, posting_media_quota_needs_read(&pmedia_test_quota_state, 8600));
    pmedia_test_quota_state.used = 10;
    CHECK(test, posting_media_quota_needs_read(&pmedia_test_quota_state, 5000));
    pmedia_test_quota_state.used = 11;
    CHECK(test, posting_media_quota_needs_read(&pmedia_test_quota_state, 5000));
}

static void pmedia_test_quota_set_reading_clears_call_and_holds_full(ctest_t *test) {
    posting_media_quota_reading reading = {7, 10};
    uint32_t wait_s;
    pmedia_test_reset_quota();
    pmedia_test_quota_state.call = 42;
    wait_s = posting_media_quota_set_reading(&pmedia_test_quota_state, 5000, &reading);
    CHECK_EQ_U64(test, wait_s, 0);
    CHECK_EQ_U64(test, pmedia_test_quota_state.set, 1);
    CHECK_EQ_U64(test, pmedia_test_quota_state.used, 7);
    CHECK_EQ_U64(test, pmedia_test_quota_state.total, 10);
    CHECK_EQ_I64(test, pmedia_test_quota_state.read_utc, 5000);
    CHECK_EQ_U64(test, pmedia_test_quota_state.call, 0);
    reading.used = 10;
    pmedia_test_quota_state.call = 9;
    wait_s = posting_media_quota_set_reading(&pmedia_test_quota_state, 6000, &reading);
    CHECK_EQ_U64(test, wait_s, 3600);
    CHECK_EQ_U64(test, pmedia_test_quota_state.call, 0);
    CHECK_EQ_I64(test, pmedia_test_quota_state.read_utc, 6000);
    reading.used = 11;
    wait_s = posting_media_quota_set_reading(&pmedia_test_quota_state, 7000, &reading);
    CHECK_EQ_U64(test, wait_s, 3600);
}

static void pmedia_test_quota_hold_and_clear(ctest_t *test) {
    int64_t now_utc = 1800000000;
    uint32_t wait_s;
    pmedia_test_reset_quota();
    pmedia_test_quota_state.set = 1;
    pmedia_test_quota_state.used = 10;
    pmedia_test_quota_state.total = 10;
    pmedia_test_quota_state.live_count = 2;
    pmedia_test_quota_state.live_utc[0] = now_utc - 86399;
    pmedia_test_quota_state.live_utc[1] = now_utc - 10;
    wait_s = posting_media_quota_hold(&pmedia_test_quota_state, now_utc);
    CHECK_EQ_U64(test, wait_s, 1);
    pmedia_test_quota_state.used = 9;
    wait_s = posting_media_quota_hold(&pmedia_test_quota_state, now_utc);
    CHECK_EQ_U64(test, wait_s, 0);
    pmedia_test_quota_state.call = 7;
    posting_media_quota_clear(&pmedia_test_quota_state);
    CHECK_EQ_U64(test, pmedia_test_quota_state.call, 0);
    CHECK_EQ_U64(test, pmedia_test_quota_state.set, 0);
    CHECK(test, posting_media_quota_needs_read(&pmedia_test_quota_state, now_utc));
}

static void pmedia_test_quota_ring_holds_128_and_overwrites_oldest(ctest_t *test) {
    int64_t now_utc = 1800000000;
    pmedia_test_fill_ring(now_utc);
    CHECK_EQ_U64(test, pmedia_test_quota_state.live_count, 128);
    CHECK_EQ_U64(test, pmedia_test_quota_state.live_head, 0);
    CHECK_EQ_U64(test, pmedia_test_quota_state.used, 128);
    CHECK_EQ_I64(test, pmedia_test_quota_state.live_utc[0], now_utc - 128);
    CHECK_EQ_I64(test, pmedia_test_quota_state.live_utc[127], now_utc - 1);
    posting_media_quota_record_live(&pmedia_test_quota_state, now_utc, true);
    CHECK_EQ_U64(test, pmedia_test_quota_state.live_count, 128);
    CHECK_EQ_U64(test, pmedia_test_quota_state.live_head, 1);
    CHECK_EQ_U64(test, pmedia_test_quota_state.used, 129);
    CHECK_EQ_I64(test, pmedia_test_quota_state.live_utc[0], now_utc);
    CHECK_EQ_I64(test, pmedia_test_quota_state.live_utc[1], now_utc - 127);
    CHECK_EQ_U64(test, posting_media_quota_hold(&pmedia_test_quota_state, now_utc), 3600);
}

static void pmedia_test_quota_ring_wrap_selects_oldest_in_window(ctest_t *test) {
    int64_t now_utc = 1800000000;
    pmedia_test_fill_ring(now_utc);
    pmedia_test_quota_state.live_utc[0] = now_utc - 100000;
    pmedia_test_quota_state.live_utc[1] = now_utc - 86399;
    for (size_t index = 2; index < POSTING_MEDIA_WINDOW_CAP; index++) {
        pmedia_test_quota_state.live_utc[index] = now_utc - 10;
    }
    CHECK_EQ_U64(test, posting_media_quota_hold(&pmedia_test_quota_state, now_utc), 1);
    posting_media_quota_record_live(&pmedia_test_quota_state, now_utc, true);
    CHECK_EQ_U64(test, pmedia_test_quota_state.live_head, 1);
    CHECK_EQ_U64(test, posting_media_quota_hold(&pmedia_test_quota_state, now_utc), 1);
    posting_media_quota_record_live(&pmedia_test_quota_state, now_utc, true);
    CHECK_EQ_U64(test, pmedia_test_quota_state.live_head, 2);
    CHECK_EQ_U64(test, posting_media_quota_hold(&pmedia_test_quota_state, now_utc), 3600);
}

static void pmedia_test_quota_wait_clamps_to_one_and_3600(ctest_t *test) {
    int64_t now_utc = 1800000000;
    pmedia_test_reset_quota();
    pmedia_test_window.live_utc = pmedia_test_live;
    pmedia_test_window.head = 127;
    pmedia_test_window.count = 2;
    pmedia_test_live[127] = now_utc - 86399;
    pmedia_test_live[0] = now_utc - 10;
    CHECK_EQ_U64(test, posting_media_quota_wait(128, 128, now_utc, &pmedia_test_window), 1);
    pmedia_test_live[127] = now_utc - 82800;
    CHECK_EQ_U64(test, posting_media_quota_wait(128, 128, now_utc, &pmedia_test_window), 3600);
    pmedia_test_live[127] = now_utc - 82799;
    CHECK_EQ_U64(test, posting_media_quota_wait(128, 128, now_utc, &pmedia_test_window), 3600);
    pmedia_test_live[127] = now_utc - 86400;
    CHECK_EQ_U64(test, posting_media_quota_wait(128, 128, now_utc, &pmedia_test_window), 3600);
    pmedia_test_live[127] = now_utc + 1;
    CHECK_EQ_U64(test, posting_media_quota_wait(128, 128, now_utc, &pmedia_test_window), 3600);
    CHECK_EQ_U64(test, posting_media_quota_wait(127, 128, now_utc, &pmedia_test_window), 0);
    pmedia_test_window.count = 0;
    CHECK_EQ_U64(test, posting_media_quota_wait(128, 128, now_utc, &pmedia_test_window), 3600);
    CHECK_EQ_U64(test, posting_media_quota_wait(128, 128, now_utc, NULL), 3600);
}

static void pmedia_test_quota_record_live_uncounted_and_saturated(ctest_t *test) {
    pmedia_test_reset_quota();
    posting_media_quota_record_live(&pmedia_test_quota_state, 100, false);
    CHECK_EQ_U64(test, pmedia_test_quota_state.live_count, 0);
    CHECK_EQ_U64(test, pmedia_test_quota_state.used, 0);
    posting_media_quota_record_live(&pmedia_test_quota_state, 100, true);
    CHECK_EQ_U64(test, pmedia_test_quota_state.live_count, 1);
    CHECK_EQ_U64(test, pmedia_test_quota_state.used, 0);
    pmedia_test_quota_state.set = 1;
    pmedia_test_quota_state.used = 4294967295;
    posting_media_quota_record_live(&pmedia_test_quota_state, 100, true);
    CHECK_EQ_U64(test, pmedia_test_quota_state.used, 4294967295);
    CHECK_EQ_U64(test, pmedia_test_quota_state.live_count, 2);
}

static void pmedia_test_quota_decide_ok_limited_and_auth(ctest_t *test) {
    posting_media_quota_decision decision;
    posting_media_quota_decide(POSTING_MEDIA_OUTCOME_OK, 9999, &decision);
    CHECK_EQ_U64(test, decision.action, 0);
    CHECK_EQ_U64(test, decision.wait_s, 0);
    CHECK_EQ_U64(test, decision.alert, 0);
    CHECK_EQ_U64(test, decision.retryable, 0);
    posting_media_quota_decide(POSTING_MEDIA_OUTCOME_LIMITED, 10, &decision);
    CHECK_EQ_U64(test, decision.action, 1);
    CHECK_EQ_U64(test, decision.wait_s, 360);
    posting_media_quota_decide(POSTING_MEDIA_OUTCOME_LIMITED, 5000, &decision);
    CHECK_EQ_U64(test, decision.action, 1);
    CHECK_EQ_U64(test, decision.wait_s, 3600);
    posting_media_quota_decide(POSTING_MEDIA_OUTCOME_LIMITED, 1000, &decision);
    CHECK_EQ_U64(test, decision.wait_s, 1000);
    posting_media_quota_decide(POSTING_MEDIA_OUTCOME_UNAUTHORIZED, 0, &decision);
    CHECK_EQ_U64(test, decision.action, 2);
    CHECK_EQ_U64(test, decision.alert, 1);
    posting_media_quota_decide(POSTING_MEDIA_OUTCOME_NOT_CONFIGURED, 0, &decision);
    CHECK_EQ_U64(test, decision.action, 2);
    CHECK_EQ_U64(test, decision.alert, 1);
}

static void pmedia_test_quota_decide_retries_other_outcomes(ctest_t *test) {
    posting_media_quota_decision decision;
    posting_media_quota_decide(POSTING_MEDIA_OUTCOME_UNREACHABLE, 10, &decision);
    CHECK_EQ_U64(test, decision.action, 3);
    CHECK_EQ_U64(test, decision.wait_s, 60);
    CHECK_EQ_U64(test, decision.retryable, 1);
    CHECK_EQ_U64(test, decision.alert, 0);
    posting_media_quota_decide(POSTING_MEDIA_OUTCOME_REFUSED, 120, &decision);
    CHECK_EQ_U64(test, decision.action, 3);
    CHECK_EQ_U64(test, decision.wait_s, 120);
    CHECK_EQ_U64(test, decision.retryable, 1);
    posting_media_quota_decide(POSTING_MEDIA_OUTCOME_UNKNOWN, 5000, &decision);
    CHECK_EQ_U64(test, decision.action, 3);
    CHECK_EQ_U64(test, decision.wait_s, 3600);
}

static void pmedia_test_backoff_doubles_until_cap(ctest_t *test) {
    CHECK_EQ_U64(test, posting_media_backoff_s(60, 900, 0), 60);
    CHECK_EQ_U64(test, posting_media_backoff_s(60, 900, 1), 120);
    CHECK_EQ_U64(test, posting_media_backoff_s(60, 900, 2), 240);
    CHECK_EQ_U64(test, posting_media_backoff_s(60, 900, 3), 480);
    CHECK_EQ_U64(test, posting_media_backoff_s(60, 900, 4), 900);
    CHECK_EQ_U64(test, posting_media_backoff_s(60, 900, 9), 900);
    CHECK_EQ_U64(test, posting_media_backoff_s(900, 900, 0), 900);
    CHECK_EQ_U64(test, posting_media_backoff_s(0, 900, 3), 0);
    CHECK_EQ_U64(test, posting_media_backoff_s(60, 0, 3), 0);
}

static void pmedia_test_left_after_and_clamp_wait(ctest_t *test) {
    CHECK_EQ_U64(test, posting_media_left_after(10, 1, 100), 10);
    CHECK_EQ_U64(test, posting_media_left_after(10, 0, 4), 6);
    CHECK_EQ_U64(test, posting_media_left_after(10, 0, 10), 0);
    CHECK_EQ_U64(test, posting_media_left_after(10, 0, 11), 0);
    CHECK_EQ_U64(test, posting_media_left_after(0, 0, 0), 0);
    CHECK_EQ_U64(test, posting_media_clamp_wait(0), 0);
    CHECK_EQ_U64(test, posting_media_clamp_wait(5), 5);
    CHECK_EQ_U64(test, posting_media_clamp_wait(3600), 3600);
    CHECK_EQ_U64(test, posting_media_clamp_wait(3601), 3600);
}

static void pmedia_test_time_utc_converts_microseconds(ctest_t *test) {
    CHECK_EQ_I64(test, posting_media_time_utc(INT64_MIN), 0);
    CHECK_EQ_I64(test, posting_media_time_utc(0), 0);
    CHECK_EQ_I64(test, posting_media_time_utc(1999999), 1);
    CHECK_EQ_I64(test, posting_media_time_utc(((int64_t)1769936400) * 1000000), 1769936400);
    CHECK_EQ_I64(test, posting_media_time_utc(-1500000), -1);
}

CTEST_SUITE("posting_media_quota",
            {"needs_read_boundaries", pmedia_test_quota_needs_read_boundaries},
            {"set_reading_clears_call_and_holds_full", pmedia_test_quota_set_reading_clears_call_and_holds_full},
            {"hold_and_clear", pmedia_test_quota_hold_and_clear},
            {"ring_holds_128_and_overwrites_oldest", pmedia_test_quota_ring_holds_128_and_overwrites_oldest},
            {"ring_wrap_selects_oldest_in_window", pmedia_test_quota_ring_wrap_selects_oldest_in_window},
            {"wait_clamps_to_one_and_3600", pmedia_test_quota_wait_clamps_to_one_and_3600},
            {"record_live_uncounted_and_saturated", pmedia_test_quota_record_live_uncounted_and_saturated},
            {"decide_ok_limited_and_auth", pmedia_test_quota_decide_ok_limited_and_auth},
            {"decide_retries_other_outcomes", pmedia_test_quota_decide_retries_other_outcomes},
            {"backoff_doubles_until_cap", pmedia_test_backoff_doubles_until_cap},
            {"left_after_and_clamp_wait", pmedia_test_left_after_and_clamp_wait},
            {"time_utc_converts_microseconds", pmedia_test_time_utc_converts_microseconds})
