#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_stops/posting_stops.h"

enum { STOPS_NOON = 1800000000, STOPS_CHANNEL = 3 };

static posting_stops stops_book;

static int64_t stops_time_us(int64_t after_s) {
    return ((int64_t)STOPS_NOON + after_s) * 1000000;
}

static uint8_t stops_cause(int64_t after_s) {
    return posting_stops_at(&stops_book, STOPS_CHANNEL, STOPS_NOON + after_s);
}

static void stops_set(uint8_t enabled, int64_t after_s) {
    posting_stops_switch(&stops_book, STOPS_CHANNEL, enabled, stops_time_us(after_s));
}

static void t_stops_a_channel_is_off_until_its_first_switch(ctest_t *test) {
    memset(&stops_book, 0, sizeof stops_book);
    CHECK_EQ_U64(test, stops_cause(0), POSTING_STOPS_OFF);
    stops_set(1u, 100);
    CHECK_EQ_U64(test, stops_cause(-1000000), POSTING_STOPS_OFF);
    CHECK_EQ_U64(test, stops_cause(99), POSTING_STOPS_OFF);
    CHECK_EQ_U64(test, stops_cause(100), POSTING_STOPS_NONE);
    CHECK_EQ_U64(test, stops_cause(500), POSTING_STOPS_NONE);
    CHECK_EQ_U64(test, posting_stops_at(&stops_book, 4u, STOPS_NOON + 500), POSTING_STOPS_OFF);
}

static void t_stops_a_halt_ends_with_the_switch_or_a_new_key(ctest_t *test) {
    memset(&stops_book, 0, sizeof stops_book);
    stops_set(1u, 0);
    posting_stops_halt(&stops_book, STOPS_CHANNEL, stops_time_us(100));
    posting_stops_halt(&stops_book, STOPS_CHANNEL, stops_time_us(150));
    CHECK_EQ_U64(test, stops_cause(99), POSTING_STOPS_NONE);
    CHECK_EQ_U64(test, stops_cause(100), POSTING_STOPS_HALTED);
    stops_set(1u, 200);
    CHECK_EQ_U64(test, stops_cause(199), POSTING_STOPS_HALTED);
    CHECK_EQ_U64(test, stops_cause(200), POSTING_STOPS_NONE);
    posting_stops_halt(&stops_book, STOPS_CHANNEL, stops_time_us(300));
    posting_stops_resume(&stops_book, STOPS_CHANNEL, stops_time_us(400));
    CHECK_EQ_U64(test, stops_cause(399), POSTING_STOPS_HALTED);
    CHECK_EQ_U64(test, stops_cause(400), POSTING_STOPS_NONE);
}

static void t_stops_a_switched_off_channel_does_not_halt_or_resume(ctest_t *test) {
    memset(&stops_book, 0, sizeof stops_book);
    posting_stops_halt(&stops_book, STOPS_CHANNEL, stops_time_us(100));
    CHECK_EQ_U64(test, stops_cause(100), POSTING_STOPS_OFF);
    posting_stops_resume(&stops_book, STOPS_CHANNEL, stops_time_us(200));
    CHECK_EQ_U64(test, stops_cause(200), POSTING_STOPS_OFF);
}

static void t_stops_the_last_four_are_kept(ctest_t *test) {
    memset(&stops_book, 0, sizeof stops_book);
    for (int64_t turn = 0; turn < 6; turn++) {
        stops_set(1u, turn * 100 + 50);
        stops_set(0u, turn * 100 + 100);
    }
    CHECK_EQ_U64(test, stops_cause(600), POSTING_STOPS_OFF);
    CHECK_EQ_U64(test, stops_cause(520), POSTING_STOPS_OFF);
    CHECK_EQ_U64(test, stops_cause(560), POSTING_STOPS_NONE);
    CHECK_EQ_U64(test, stops_cause(220), POSTING_STOPS_OFF);
    CHECK_EQ_U64(test, stops_cause(120), POSTING_STOPS_NONE);
}

static void t_stops_an_unknown_or_turned_back_clock_claims_nothing(ctest_t *test) {
    memset(&stops_book, 0, sizeof stops_book);
    posting_stops_switch(&stops_book, STOPS_CHANNEL, 1u, INT64_MIN);
    CHECK_EQ_U64(test, stops_cause(0), POSTING_STOPS_NONE);
    posting_stops_switch(&stops_book, STOPS_CHANNEL, 0u, INT64_MIN);
    CHECK_EQ_U64(test, stops_cause(0), POSTING_STOPS_NONE);
    stops_set(1u, 100);
    stops_set(0u, 500);
    stops_set(1u, 400);
    CHECK_EQ_U64(test, stops_cause(450), POSTING_STOPS_NONE);
}

static void t_stops_foreign_channels_and_far_times_are_harmless(ctest_t *test) {
    memset(&stops_book, 0, sizeof stops_book);
    posting_stops_switch(&stops_book, 0u, 1u, 1);
    posting_stops_switch(&stops_book, 17u, 1u, 1);
    posting_stops_switch(&stops_book, 16u, 1u, 1);
    CHECK_EQ_U64(test, posting_stops_at(&stops_book, 0u, 5), POSTING_STOPS_NONE);
    CHECK_EQ_U64(test, posting_stops_at(&stops_book, 17u, 5), POSTING_STOPS_NONE);
    CHECK_EQ_U64(test, posting_stops_at(&stops_book, 16u, INT64_MAX), POSTING_STOPS_NONE);
    CHECK_EQ_U64(test, posting_stops_at(&stops_book, 15u, INT64_MAX), POSTING_STOPS_OFF);
    CHECK_EQ_U64(test, posting_stops_at(&stops_book, 15u, INT64_MIN), POSTING_STOPS_OFF);
    CHECK_EQ_U64(test, sizeof stops_book, 1920);
}

static uint64_t stops_left(int64_t after_s) {
    return posting_stops_pause_left_s(&stops_book, STOPS_CHANNEL, STOPS_NOON + after_s);
}

static void t_stops_the_longest_pause_holds_and_is_no_stop(ctest_t *test) {
    memset(&stops_book, 0, sizeof stops_book);
    stops_set(1u, 0);
    CHECK_EQ_U64(test, stops_left(0), 0u);
    posting_stops_pause(&stops_book, STOPS_CHANNEL, stops_time_us(100), 60u);
    posting_stops_pause(&stops_book, STOPS_CHANNEL, stops_time_us(110), 5u);
    CHECK_EQ_U64(test, stops_left(110), 50u);
    CHECK_EQ_U64(test, stops_left(159), 1u);
    CHECK_EQ_U64(test, stops_left(160), 0u);
    CHECK_EQ_U64(test, stops_cause(120), POSTING_STOPS_NONE);
    CHECK_EQ_U64(test, posting_stops_pause_left_s(&stops_book, 4u, STOPS_NOON + 110), 0u);
}

static void t_stops_a_pause_of_a_foreign_channel_or_time_is_harmless(ctest_t *test) {
    memset(&stops_book, 0, sizeof stops_book);
    posting_stops_pause(&stops_book, 0u, stops_time_us(0), 60u);
    posting_stops_pause(&stops_book, 17u, stops_time_us(0), 60u);
    posting_stops_pause(&stops_book, STOPS_CHANNEL, INT64_MIN, 60u);
    posting_stops_pause(&stops_book, STOPS_CHANNEL, INT64_MAX, 60u);
    CHECK_EQ_U64(test, stops_left(0), 0u);
    CHECK_EQ_U64(test, posting_stops_pause_left_s(&stops_book, 0u, STOPS_NOON), 0u);
    CHECK_EQ_U64(test, posting_stops_pause_left_s(&stops_book, 17u, STOPS_NOON), 0u);
}

static void t_stops_a_key_that_is_missed_twice_stays_away(ctest_t *test) {
    memset(&stops_book, 0, sizeof stops_book);
    CHECK_EQ_U64(test, posting_stops_key_of(&stops_book, STOPS_CHANNEL), POSTING_STOPS_KEY_FREE);
    posting_stops_key_missed(&stops_book, STOPS_CHANNEL);
    posting_stops_key_store_open(&stops_book);
    CHECK_EQ_U64(test, posting_stops_key_of(&stops_book, STOPS_CHANNEL), POSTING_STOPS_KEY_FREE);
    posting_stops_key_missed(&stops_book, STOPS_CHANNEL);
    posting_stops_key_store_open(&stops_book);
    CHECK_EQ_U64(test, posting_stops_key_of(&stops_book, STOPS_CHANNEL), POSTING_STOPS_KEY_AWAY);
    posting_stops_key_all(&stops_book, POSTING_STOPS_KEY_LOCKED);
    CHECK_EQ_U64(test, posting_stops_key_of(&stops_book, POSTING_STOPS_CHANNELS), POSTING_STOPS_KEY_LOCKED);
    posting_stops_key_store_open(&stops_book);
    CHECK_EQ_U64(test, posting_stops_key_of(&stops_book, STOPS_CHANNEL), POSTING_STOPS_KEY_FREE);
    posting_stops_key_missed(&stops_book, STOPS_CHANNEL);
    posting_stops_key_came(&stops_book, STOPS_CHANNEL);
    CHECK_EQ_U64(test, posting_stops_key_of(&stops_book, STOPS_CHANNEL), POSTING_STOPS_KEY_FREE);
    posting_stops_key_missed(&stops_book, 0u);
    posting_stops_key_came(&stops_book, 17u);
    CHECK_EQ_U64(test, posting_stops_key_of(&stops_book, 17u), POSTING_STOPS_KEY_FREE);
}

static void t_stops_a_pause_ends_with_the_service_that_asked_for_it(ctest_t *test) {
    memset(&stops_book, 0, sizeof stops_book);
    posting_stops_serves(&stops_book, STOPS_CHANNEL, 2u);
    posting_stops_pause(&stops_book, STOPS_CHANNEL, stops_time_us(0), 600u);
    posting_stops_serves(&stops_book, STOPS_CHANNEL, 2u);
    CHECK_EQ_U64(test, posting_stops_pause_left_s(&stops_book, STOPS_CHANNEL, STOPS_NOON), 600u);
    posting_stops_serves(&stops_book, STOPS_CHANNEL, 3u);
    CHECK_EQ_U64(test, posting_stops_pause_left_s(&stops_book, STOPS_CHANNEL, STOPS_NOON), 0u);
    CHECK_EQ_U64(test, posting_stops_service_of(&stops_book, STOPS_CHANNEL), 3u);
    posting_stops_serves(&stops_book, 17u, 3u);
    CHECK_EQ_U64(test, posting_stops_service_of(&stops_book, 17u), 0u);
}

CTEST_SUITE("posting_stops",
            {"a_pause_ends_with_the_service_that_asked_for_it", t_stops_a_pause_ends_with_the_service_that_asked_for_it},
            {"a_key_that_is_missed_twice_stays_away", t_stops_a_key_that_is_missed_twice_stays_away},
            {"the_longest_pause_holds_and_is_no_stop", t_stops_the_longest_pause_holds_and_is_no_stop},
            {"a_pause_of_a_foreign_channel_or_time_is_harmless", t_stops_a_pause_of_a_foreign_channel_or_time_is_harmless},
            {"a_channel_is_off_until_its_first_switch", t_stops_a_channel_is_off_until_its_first_switch},
            {"a_halt_ends_with_the_switch_or_a_new_key", t_stops_a_halt_ends_with_the_switch_or_a_new_key},
            {"a_switched_off_channel_does_not_halt_or_resume", t_stops_a_switched_off_channel_does_not_halt_or_resume},
            {"the_last_four_are_kept", t_stops_the_last_four_are_kept},
            {"an_unknown_or_turned_back_clock_claims_nothing", t_stops_an_unknown_or_turned_back_clock_claims_nothing},
            {"foreign_channels_and_far_times_are_harmless", t_stops_foreign_channels_and_far_times_are_harmless})
