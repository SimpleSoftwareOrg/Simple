#include "ctest/ctest.h"
#include "systems/posting/editorial/notices/tests/notices_bench.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"

enum { STAFF = POSTING_KEYS_TELEGRAM_BOT_STAFF - 1 };

static notices_bench key_bench;

static void key_seen(uint8_t state, uint8_t held) {
    channels_store_seen event = {.at_utc = 1, .state = state};
    event.held[STAFF] = held;
    notices_bench_store(&key_bench, &event);
}

static void key_stops(uint8_t why) {
    channels_notice_ended ended = {.result = CHANNELS_NOTICE_NOT_SENT, .stopped = 1u, .why = why};
    notices_bench_open(&key_bench);
    notices_bench_switch(&key_bench, 1u, NOTICES_BENCH_NOON);
    ended.number = notices_bench_state()->number;
    key_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_MISSING);
    notices_bench_ended(&key_bench, &ended, NOTICES_BENCH_NOON);
    (void)notices_bench_tick(&key_bench, NOTICES_BENCH_NOON + NOTICES_GAP_S);
}

static void t_staff_notices_come_on_again_with_their_key(ctest_t *test) {
    key_stops(CHANNELS_NOTICE_WHY_NO_KEY);
    CHECK(test, notices_bench_state()->settings.enabled == 0u && notices_uses_its_key(notices_bench_state()));
    notices_bench_restart(&key_bench);
    key_seen(CHANNELS_STORE_LOCKED, CHANNELS_STORE_KEY_NOT_KNOWN);
    CHECK_EQ_U64(test, notices_bench_state()->settings.enabled, 0u);
    key_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE);
    CHECK(test, key_bench.wake_s != 0u);
    (void)notices_bench_tick(&key_bench, NOTICES_BENCH_NOON + NOTICES_GAP_S + NOTICES_GATHER_S);
    CHECK_EQ_U64(test, notices_bench_state()->settings.enabled, 1u);
    CHECK_EQ_I64(test, notices_bench_state()->settings.chat_id, NOTICES_BENCH_CHAT);
    CHECK_EQ_U64(test, notices_bench_state()->settings.person, 0u);
}

static void t_an_off_while_the_message_is_on_its_way_stays(ctest_t *test) {
    channels_notice_ended ended = {.result = CHANNELS_NOTICE_NOT_SENT, .stopped = 1u, .why = CHANNELS_NOTICE_WHY_NO_KEY};
    notices_bench_open(&key_bench);
    notices_bench_switch(&key_bench, 1u, NOTICES_BENCH_NOON);
    ended.number = notices_bench_state()->number;
    key_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_MISSING);
    notices_bench_choose(&key_bench, NOTICES_BENCH_CHAT, 0u, NOTICES_BENCH_NOON);
    notices_bench_ended(&key_bench, &ended, NOTICES_BENCH_NOON);
    key_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE);
    (void)notices_bench_tick(&key_bench, NOTICES_BENCH_NOON + NOTICES_GAP_S + NOTICES_GATHER_S);
    CHECK_EQ_U64(test, notices_bench_state()->settings.enabled, 0u);
}

static void t_a_stop_for_another_reason_or_by_hand_stays(ctest_t *test) {
    key_stops(CHANNELS_NOTICE_WHY_OTHER_CHAT);
    key_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE);
    (void)notices_bench_tick(&key_bench, NOTICES_BENCH_NOON + NOTICES_GAP_S + NOTICES_GATHER_S);
    CHECK_EQ_U64(test, notices_bench_state()->settings.enabled, 0u);
    key_stops(CHANNELS_NOTICE_WHY_NO_KEY);
    notices_bench_choose(&key_bench, NOTICES_BENCH_CHAT, 0u, NOTICES_BENCH_NOON);
    CHECK(test, !notices_uses_its_key(notices_bench_state()));
    key_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE);
    (void)notices_bench_tick(&key_bench, NOTICES_BENCH_NOON + NOTICES_GAP_S + NOTICES_GATHER_S);
    CHECK_EQ_U64(test, notices_bench_state()->settings.enabled, 0u);
}

static void t_a_new_group_together_with_a_new_time_ends_the_waiting(ctest_t *test) {
    editorial_notices_set moved;
    key_stops(CHANNELS_NOTICE_WHY_NO_KEY);
    moved = notices_bench_state()->settings;
    moved.daily_min += 60u;
    notices_bench_set(&key_bench, &moved, NOTICES_BENCH_NOON);
    CHECK(test, notices_uses_its_key(notices_bench_state()));
    moved.daily_min += 60u;
    moved.chat_id -= 1;
    notices_bench_set(&key_bench, &moved, NOTICES_BENCH_NOON);
    CHECK(test, !notices_uses_its_key(notices_bench_state()));
    key_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE);
    (void)notices_bench_tick(&key_bench, NOTICES_BENCH_NOON + NOTICES_GAP_S + NOTICES_GATHER_S);
    CHECK_EQ_U64(test, notices_bench_state()->settings.enabled, 0u);
}

static void t_a_store_that_refuses_is_heard(ctest_t *test) {
    channels_notice_ended ended = {.result = CHANNELS_NOTICE_NOT_SENT, .stopped = 1u, .why = CHANNELS_NOTICE_WHY_NO_KEY};
    notices_bench_open(&key_bench);
    notices_bench_switch(&key_bench, 1u, NOTICES_BENCH_NOON);
    ended.number = notices_bench_state()->number;
    key_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE);
    notices_bench_ended(&key_bench, &ended, NOTICES_BENCH_NOON);
    CHECK(test, !notices_goes_on_alone(notices_bench_state()));
    key_seen(CHANNELS_STORE_REFUSES, CHANNELS_STORE_KEY_NOT_KNOWN);
    CHECK(test, notices_goes_on_alone(notices_bench_state()));
    key_seen(CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE);
    (void)notices_bench_tick(&key_bench, NOTICES_BENCH_NOON + NOTICES_GAP_S + NOTICES_GATHER_S);
    CHECK_EQ_U64(test, notices_bench_state()->settings.enabled, 1u);
}

CTEST_SUITE("notices_key",
            {"staff_notices_come_on_again_with_their_key", t_staff_notices_come_on_again_with_their_key},
            {"an_off_while_the_message_is_on_its_way_stays", t_an_off_while_the_message_is_on_its_way_stays},
            {"a_new_group_together_with_a_new_time_ends_the_waiting", t_a_new_group_together_with_a_new_time_ends_the_waiting},
            {"a_store_that_refuses_is_heard", t_a_store_that_refuses_is_heard},
            {"a_stop_for_another_reason_or_by_hand_stays", t_a_stop_for_another_reason_or_by_hand_stays})
