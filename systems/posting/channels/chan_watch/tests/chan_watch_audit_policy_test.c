#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

static bool chan_watch_audit_step_config(uint32_t person, uint32_t first_delay_s, uint32_t repeat_s,
                                         uint16_t watch_days) {
    channels_watch_config event;
    memset(&event, 0, sizeof event);
    event.person = person;
    event.first_delay_s = first_delay_s;
    event.repeat_s = repeat_s;
    event.watch_days = watch_days;
    return chan_watch_bench_step(CHANNELS_WATCH_CONFIG, &event, sizeof event);
}

static void chan_watch_audit_check_config_accepted(ctest_t *test, uint32_t first_delay_s, uint32_t repeat_s,
                                                   uint16_t watch_days) {
    chan_watch_policy policy;
    CHECK(test, chan_watch_audit_step_config(1, first_delay_s, repeat_s, watch_days));
    CHECK(test, chan_watch_audit_no_outputs());
    policy = chan_watch_policy_of(chan_watch_bench_book());
    CHECK_EQ_U64(test, policy.first_delay_s, first_delay_s);
    CHECK_EQ_U64(test, policy.repeat_s, repeat_s);
    CHECK_EQ_U64(test, policy.watch_days, watch_days);
}

static void chan_watch_audit_check_config_refused(ctest_t *test, uint32_t first_delay_s, uint32_t repeat_s,
                                                  uint16_t watch_days) {
    static chan_watch_book before;
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_step_config(1, first_delay_s, repeat_s, watch_days));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_check_person_zero_config_refused(ctest_t *test) {
    static chan_watch_book before;
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_step_config(0, 600, 21600, 14));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_preset_invalid_policy(ctest_t *test, uint32_t first_delay_s, uint32_t repeat_s,
                                                   uint16_t watch_days) {
    static chan_watch_book preset;
    chan_watch_policy policy;
    memset(&preset, 0, sizeof preset);
    preset.policy_set = 1;
    preset.policy.first_delay_s = first_delay_s;
    preset.policy.repeat_s = repeat_s;
    preset.policy.watch_days = watch_days;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_preset(&preset));
    policy = chan_watch_policy_of(chan_watch_bench_book());
    CHECK_EQ_U64(test, policy.first_delay_s, 600);
    CHECK_EQ_U64(test, policy.repeat_s, 21600);
    CHECK_EQ_U64(test, policy.watch_days, 14);
}

static void chan_watch_audit_t_config_person_zero_refused(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_person_zero_config_refused(test);
}

static void chan_watch_audit_t_first_delay_60_accepted_59_refused(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_config_accepted(test, 60, 21600, 14);
    chan_watch_audit_check_config_refused(test, 59, 21600, 14);
    CHECK_EQ_U64(test, chan_watch_policy_of(chan_watch_bench_book()).first_delay_s, 60);
}

static void chan_watch_audit_t_first_delay_86400_accepted_86401_refused(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_config_accepted(test, 86400, 21600, 14);
    chan_watch_audit_check_config_refused(test, 86401, 21600, 14);
    CHECK_EQ_U64(test, chan_watch_policy_of(chan_watch_bench_book()).first_delay_s, 86400);
}

static void chan_watch_audit_t_repeat_300_accepted_299_refused(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_config_accepted(test, 600, 300, 14);
    chan_watch_audit_check_config_refused(test, 600, 299, 14);
    CHECK_EQ_U64(test, chan_watch_policy_of(chan_watch_bench_book()).repeat_s, 300);
}

static void chan_watch_audit_t_repeat_604800_accepted_604801_refused(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_config_accepted(test, 600, 604800, 14);
    chan_watch_audit_check_config_refused(test, 600, 604801, 14);
    CHECK_EQ_U64(test, chan_watch_policy_of(chan_watch_bench_book()).repeat_s, 604800);
}

static void chan_watch_audit_t_watch_days_1_accepted_0_refused(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_config_accepted(test, 600, 21600, 1);
    chan_watch_audit_check_config_refused(test, 600, 21600, 0);
    CHECK_EQ_U64(test, chan_watch_policy_of(chan_watch_bench_book()).watch_days, 1);
}

static void chan_watch_audit_t_watch_days_90_accepted_91_refused(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_config_accepted(test, 600, 21600, 90);
    chan_watch_audit_check_config_refused(test, 600, 21600, 91);
    CHECK_EQ_U64(test, chan_watch_policy_of(chan_watch_bench_book()).watch_days, 90);
}

static void chan_watch_audit_t_stored_policy_first_delay_59_falls_back(ctest_t *test) {
    chan_watch_audit_preset_invalid_policy(test, 59, 21600, 14);
}

static void chan_watch_audit_t_stored_policy_repeat_299_falls_back(ctest_t *test) {
    chan_watch_audit_preset_invalid_policy(test, 600, 299, 14);
}

static void chan_watch_audit_t_stored_policy_watch_days_91_falls_back(ctest_t *test) {
    chan_watch_audit_preset_invalid_policy(test, 600, 21600, 91);
}

static void chan_watch_audit_t_clock_tick_unknown_time_starts_no_check(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    chan_watch_pub_view view;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(70, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x70"));
    chan_watch_bench_make_id(pub_id, 70);
    chan_watch_bench_set_unknown_time();
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(600));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_WATCH_STARTED), 0);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_WAITING);
}

static void chan_watch_audit_t_clock_tick_unknown_time_keeps_expired_item(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    chan_watch_pub_view view;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(71, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x71"));
    CHECK(test, chan_watch_bench_set_until(71, 3, CHAN_WATCH_BENCH_BASE_TIME_S + 300));
    chan_watch_bench_make_id(pub_id, 71);
    chan_watch_bench_set_unknown_time();
    CHECK(test, chan_watch_bench_tick(1000));
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_WAITING);
}

CTEST_SUITE("chan_watch_audit_policy",
            {"config_person_zero_refused", chan_watch_audit_t_config_person_zero_refused},
            {"first_delay_60_accepted_59_refused", chan_watch_audit_t_first_delay_60_accepted_59_refused},
            {"first_delay_86400_accepted_86401_refused",
             chan_watch_audit_t_first_delay_86400_accepted_86401_refused},
            {"repeat_300_accepted_299_refused", chan_watch_audit_t_repeat_300_accepted_299_refused},
            {"repeat_604800_accepted_604801_refused", chan_watch_audit_t_repeat_604800_accepted_604801_refused},
            {"watch_days_1_accepted_0_refused", chan_watch_audit_t_watch_days_1_accepted_0_refused},
            {"watch_days_90_accepted_91_refused", chan_watch_audit_t_watch_days_90_accepted_91_refused},
            {"stored_policy_first_delay_59_falls_back",
             chan_watch_audit_t_stored_policy_first_delay_59_falls_back},
            {"stored_policy_repeat_299_falls_back", chan_watch_audit_t_stored_policy_repeat_299_falls_back},
            {"stored_policy_watch_days_91_falls_back",
             chan_watch_audit_t_stored_policy_watch_days_91_falls_back},
            {"clock_tick_unknown_time_starts_no_check",
             chan_watch_audit_t_clock_tick_unknown_time_starts_no_check},
            {"clock_tick_unknown_time_keeps_expired_item",
             chan_watch_audit_t_clock_tick_unknown_time_keeps_expired_item})
