#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

static void t_default_limits_are_pinned(ctest_t *test) {
    chan_watch_policy policy;
    CHECK_EQ_U64(test, CHAN_WATCH_CAP, 1024);
    CHECK_EQ_U64(test, CHAN_WATCH_MAX_PER_TICK, 8);
    CHECK_EQ_U64(test, CHAN_WATCH_ABSENT_THRESHOLD, 2);
    CHECK_EQ_U64(test, CHAN_WATCH_DEFAULT_FIRST_DELAY_S, 600);
    CHECK_EQ_U64(test, CHAN_WATCH_DEFAULT_REPEAT_S, 21600);
    CHECK_EQ_U64(test, CHAN_WATCH_DEFAULT_DAYS, 14);
    CHECK_EQ_U64(test, CHAN_WATCH_MIN_DAYS, 1);
    CHECK_EQ_U64(test, CHAN_WATCH_MAX_DAYS, 90);
    CHECK_EQ_U64(test, CHAN_WATCH_MIN_FIRST_DELAY_S, 60);
    CHECK_EQ_U64(test, CHAN_WATCH_MAX_FIRST_DELAY_S, 86400);
    CHECK_EQ_U64(test, CHAN_WATCH_MIN_REPEAT_S, 300);
    CHECK_EQ_U64(test, CHAN_WATCH_MAX_REPEAT_S, 604800);
    CHECK_EQ_U64(test, CHAN_WATCH_RATE_MIN_S, 360);
    CHECK_EQ_U64(test, CHAN_WATCH_RATE_MAX_S, 3600);
    CHECK(test, chan_watch_bench_open());
    policy = chan_watch_policy_of(chan_watch_bench_book());
    CHECK_EQ_U64(test, policy.first_delay_s, 600);
    CHECK_EQ_U64(test, policy.repeat_s, 21600);
    CHECK_EQ_U64(test, policy.watch_days, 14);
}

static void setup_and_first_check(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_want want;
    outcall_done done;
    chan_watch_pub_view view;
    chan_watch_bench_make_id(pub_id, 1);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(1, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "rmt1"));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, chan_watch_bench_tick(598));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    CHECK(test, chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, 4);
    CHECK_EQ_U64(test, want.service, 3);
    CHECK_EQ_U64(test, want.attempts_max, 1);
    done = chan_watch_bench_make_done(want.call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    CHECK(test, chan_watch_bench_answer(&done));
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_CONFIRMED);
    CHECK_EQ_U64(test, view.next_check_s, 21600);
}

static void t_first_check_after_ten_minutes_then_six_hour_repeat(ctest_t *test) {
    setup_and_first_check(test);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(21598));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_settings_entry_changes_schedule_and_span(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    chan_watch_policy policy;
    chan_watch_pub_view view;
    chan_watch_bench_make_id(pub_id, 2);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_set_config(120, 600, 30));
    policy = chan_watch_policy_of(chan_watch_bench_book());
    CHECK_EQ_U64(test, policy.first_delay_s, 120);
    CHECK_EQ_U64(test, policy.repeat_s, 600);
    CHECK_EQ_U64(test, policy.watch_days, 30);
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(2, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "rmt2"));
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.next_check_s, 120);
    CHECK_EQ_I64(test, view.until_utc, (int64_t)CHAN_WATCH_BENCH_BASE_TIME_S + 30 * 86400);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(119));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_only_one_check_in_flight_per_channel(ctest_t *test) {
    chan_watch_channel_info info;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(1, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "p1"));
    CHECK(test, chan_watch_bench_pub_live(2, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "p2"));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(600));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    info = chan_watch_of_channel(chan_watch_bench_book(), 3);
    CHECK_EQ_U64(test, info.watch_flying, 1);
    CHECK_EQ_U64(test, info.waiting, 2);
    CHECK(test, chan_watch_bench_tick(10));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_never_starts_while_reactor_has_call_in_flight(ctest_t *test) {
    chan_watch_channel_info info;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(1, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "p1"));
    CHECK(test, chan_watch_bench_reactor_start(99, 1, 3, 3));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(600));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    info = chan_watch_of_channel(chan_watch_bench_book(), 3);
    CHECK_EQ_U64(test, info.reactor_flying, 1);
    CHECK(test, chan_watch_bench_reactor_end(99, 1, 3));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void schedule_reactor_waits(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_add_channel(4, 4, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(1, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "p1"));
    CHECK(test, chan_watch_bench_reactor_start(99, 7, 3, 3));
    CHECK(test, chan_watch_bench_reactor_start(98, 8, 4, 4));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(600));
}

static void schedule_answer(ctest_t *test, uint32_t call, uint8_t service, uint8_t outcome) {
    outcall_done done = chan_watch_bench_make_done(call, service, outcome, CHANNELS_CHECK_UNSURE);
    CHECK(test, chan_watch_bench_answer(&done));
}

static void schedule_foreign_answer(ctest_t *test, uint32_t call, uint8_t service, uint16_t operation) {
    outcall_done done = chan_watch_bench_make_done(call, service, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE);
    done.operation = operation;
    CHECK(test, chan_watch_bench_answer(&done));
}

static void t_the_answer_frees_the_channel_when_the_service_changed(ctest_t *test) {
    schedule_reactor_waits(test);
    CHECK(test, chan_watch_bench_add_channel(3, 4, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    schedule_foreign_answer(test, 7, 3, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 3).reactor_flying, 0);
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 4).reactor_flying, 1);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_the_answer_frees_the_channel_without_an_end(ctest_t *test) {
    static const uint8_t outcomes[4] = {OUTCALL_OUTCOME_OK, OUTCALL_OUTCOME_REFUSED, OUTCALL_OUTCOME_LOST,
                                        OUTCALL_OUTCOME_UNKNOWN};
    for (uint32_t index = 0; index < 4u; index++) {
        schedule_reactor_waits(test);
        schedule_answer(test, 7, 3, outcomes[index]);
        CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 3).reactor_flying, 0);
        CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 4).reactor_flying, 1);
        CHECK(test, chan_watch_bench_tick(0));
        CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    }
}

static void t_the_answer_of_another_call_frees_nothing(ctest_t *test) {
    schedule_reactor_waits(test);
    schedule_answer(test, 6, 3, OUTCALL_OUTCOME_OK);
    schedule_answer(test, 9, 4, OUTCALL_OUTCOME_OK);
    schedule_answer(test, 0, 3, OUTCALL_OUTCOME_OK);
    schedule_foreign_answer(test, 7, 3, CHANNELS_OP_NOTICE);
    schedule_foreign_answer(test, 8, 4, CHANNELS_OP_NONE);
    schedule_foreign_answer(test, 8, 4, CHANNELS_OP_MAX + 1u);
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 3).reactor_flying, 1);
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 4).reactor_flying, 1);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_at_most_eight_checks_started_per_tick(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    for (uint8_t channel = 1; channel <= 12; channel++) {
        uint8_t service = (uint8_t)(((channel - 1) % 8) + 1);
        CHECK(test, chan_watch_bench_add_channel(channel, service, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
        CHECK(test, chan_watch_bench_pub_live(channel, channel, CHAN_WATCH_BENCH_BASE_TIME_S, "pid"));
    }
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(600));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 8);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 4);
}

static void t_until_slot_and_default_span_stop_watching(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    chan_watch_pub_view view;
    chan_watch_bench_make_id(pub_id, 5);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(5, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "end1"));
    CHECK(test, chan_watch_bench_set_until(5, 3, CHAN_WATCH_BENCH_BASE_TIME_S + 300));
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_I64(test, view.until_utc, CHAN_WATCH_BENCH_BASE_TIME_S + 300);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(300));
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_NONE);
    CHECK(test, chan_watch_bench_pub_live(6, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "end2"));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(14 * 86400));
    chan_watch_bench_make_id(pub_id, 6);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_NONE);
}

static void t_every_wait_starts_after_the_idle_time(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(1, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "rmt1"));
    CHECK_EQ_U64(test, chan_watch_bench_idle(), EVTEST_IDLE_OK);
}

static void t_a_channel_worked_by_hand_is_not_looked_at(ctest_t *test) {
    editorial_channel_set event = {.channel = 3, .enabled = 1, .lang_count = 1};
    for (uint8_t mode = EDITORIAL_MODE_MANUAL; mode <= EDITORIAL_MODE_DESK; mode++) {
        CHECK(test, chan_watch_bench_open());
        CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
        CHECK(test, chan_watch_bench_pub_live(1, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "rmt1"));
        event.mode = mode;
        CHECK(test, chan_watch_bench_step(CHAN_WATCH_BENCH_CHANNEL_SET_KIND, &event, sizeof event));
        CHECK(test, chan_watch_bench_tick(7200));
        CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
        event.mode = EDITORIAL_MODE_API;
        CHECK(test, chan_watch_bench_step(CHAN_WATCH_BENCH_CHANNEL_SET_KIND, &event, sizeof event));
        CHECK(test, chan_watch_bench_tick(7200));
        CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    }
}

CTEST_SUITE("chan_watch_schedule",
            {"a_channel_worked_by_hand_is_not_looked_at", t_a_channel_worked_by_hand_is_not_looked_at},
            {"default_limits_are_pinned", t_default_limits_are_pinned},
            {"first_check_after_ten_minutes_then_six_hour_repeat",
             t_first_check_after_ten_minutes_then_six_hour_repeat},
            {"settings_entry_changes_schedule_and_span", t_settings_entry_changes_schedule_and_span},
            {"only_one_check_in_flight_per_channel", t_only_one_check_in_flight_per_channel},
            {"never_starts_while_reactor_has_call_in_flight", t_never_starts_while_reactor_has_call_in_flight},
            {"the_answer_frees_the_channel_when_the_service_changed", t_the_answer_frees_the_channel_when_the_service_changed},
            {"the_answer_frees_the_channel_without_an_end", t_the_answer_frees_the_channel_without_an_end},
            {"the_answer_of_another_call_frees_nothing", t_the_answer_of_another_call_frees_nothing},
            {"at_most_eight_checks_started_per_tick", t_at_most_eight_checks_started_per_tick},
            {"until_slot_and_default_span_stop_watching", t_until_slot_and_default_span_stop_watching},
            {"every_wait_starts_after_the_idle_time", t_every_wait_starts_after_the_idle_time})
