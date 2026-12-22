#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

static void telegram_in_refusal_settings_start(ctest_t *test) {
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_set_settings(120, 30, 10));
}

static void telegram_in_refusal_settings_check_unchanged(ctest_t *test) {
    sources_settings_set settings;
    CHECK(test, telegram_in_poll_settings(telegram_in_bench_poll(), &settings));
    CHECK_EQ_U64(test, settings.period_s, 120);
    CHECK_EQ_U64(test, settings.timeout_s, 30);
    CHECK_EQ_U64(test, settings.limit, 10);
    CHECK_EQ_U64(test, settings.channel, 1);
}

static void telegram_in_refusal_settings_refuse(ctest_t *test, const sources_settings_set *event) {
    telegram_in_refusal_settings_start(test);
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_SETTINGS_SET, event, sizeof *event));
    telegram_in_refusal_settings_check_unchanged(test);
}

static void t_telegram_in_settings_wrong_channel_ignored(ctest_t *test) {
    sources_settings_set event = {.period_s = 240, .timeout_s = 20, .limit = 5, .channel = 2};
    telegram_in_refusal_settings_refuse(test, &event);
}

static void t_telegram_in_settings_period_below_min_ignored(ctest_t *test) {
    sources_settings_set event = {.period_s = 9, .timeout_s = 30, .limit = 10, .channel = 1};
    telegram_in_refusal_settings_refuse(test, &event);
}

static void t_telegram_in_settings_period_above_max_ignored(ctest_t *test) {
    sources_settings_set event = {.period_s = 86401, .timeout_s = 30, .limit = 10, .channel = 1};
    telegram_in_refusal_settings_refuse(test, &event);
}

static void t_telegram_in_settings_timeout_above_max_ignored(ctest_t *test) {
    sources_settings_set event = {.period_s = 120, .timeout_s = 61, .limit = 10, .channel = 1};
    telegram_in_refusal_settings_refuse(test, &event);
}

static void t_telegram_in_settings_limit_below_min_ignored(ctest_t *test) {
    sources_settings_set event = {.period_s = 120, .timeout_s = 30, .limit = 0, .channel = 1};
    telegram_in_refusal_settings_refuse(test, &event);
}

static void t_telegram_in_settings_limit_above_max_ignored(ctest_t *test) {
    sources_settings_set event = {.period_s = 120, .timeout_s = 30, .limit = 65, .channel = 1};
    telegram_in_refusal_settings_refuse(test, &event);
}

static void telegram_in_refusal_enabled_check_runs(ctest_t *test) {
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_WANT), 1);
    CHECK(test, telegram_in_in_flight(telegram_in_bench_poll()));
}

static void t_telegram_in_enabled_wrong_channel_ignored(ctest_t *test) {
    sources_source_enabled_set event = {.channel = 2, .enabled = 0};
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_SOURCE_ENABLED_SET, &event, sizeof event));
    telegram_in_refusal_enabled_check_runs(test);
}

static void t_telegram_in_enabled_above_one_ignored(ctest_t *test) {
    sources_source_enabled_set event = {.channel = 1, .enabled = 2};
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_SOURCE_ENABLED_SET, &event, sizeof event));
    telegram_in_refusal_enabled_check_runs(test);
}

static void t_telegram_in_enabled_reserved_nonzero_unreachable(ctest_t *test) {
    sources_source_enabled_set event = {.channel = 1, .enabled = 0};
    event.reserved[0] = 1;
    CHECK(test, telegram_in_bench_open());
    CHECK(test, !telegram_in_bench_fold_raw(SOURCES_SOURCE_ENABLED_SET, &event, sizeof event));
    telegram_in_refusal_enabled_check_runs(test);
}

static void t_telegram_in_enabled_zero_disables_polling(ctest_t *test) {
    sources_source_enabled_set event = {.channel = 1, .enabled = 0};
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_SOURCE_ENABLED_SET, &event, sizeof event));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
    CHECK(test, !telegram_in_in_flight(telegram_in_bench_poll()));
}

static void t_telegram_in_chat_added_wrong_channel_ignored(ctest_t *test) {
    sources_chat_change event = {.channel = 2};
    CHECK(test, telegram_in_chat_hash(1, event.chat_hash));
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_CHAT_ADDED, &event, sizeof event));
    CHECK_EQ_U64(test, telegram_in_allow_count(telegram_in_bench_poll()), 0);
}

static void t_telegram_in_chat_added_zero_hash_ignored(ctest_t *test) {
    sources_chat_change event = {.channel = 1};
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_CHAT_ADDED, &event, sizeof event));
    CHECK_EQ_U64(test, telegram_in_allow_count(telegram_in_bench_poll()), 0);
}

static void t_telegram_in_chat_added_duplicate_ignored(ctest_t *test) {
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_add_chat(1));
    CHECK(test, telegram_in_bench_add_chat(1));
    CHECK_EQ_U64(test, telegram_in_allow_count(telegram_in_bench_poll()), 1);
}

static void t_telegram_in_chat_removed_wrong_channel_ignored(ctest_t *test) {
    sources_chat_change event = {.channel = 2};
    uint8_t hash[SOURCES_HASH_BYTES];
    CHECK(test, telegram_in_chat_hash(1, event.chat_hash));
    CHECK(test, telegram_in_chat_hash(1, hash));
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_add_chat(1));
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_CHAT_REMOVED, &event, sizeof event));
    CHECK_EQ_U64(test, telegram_in_allow_count(telegram_in_bench_poll()), 1);
    CHECK(test, telegram_in_chat_allowed(telegram_in_bench_poll(), hash));
}

static void t_telegram_in_chat_removed_absent_hash_ignored(ctest_t *test) {
    sources_chat_change event = {.channel = 1};
    CHECK(test, telegram_in_chat_hash(1, event.chat_hash));
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_CHAT_REMOVED, &event, sizeof event));
    CHECK_EQ_U64(test, telegram_in_allow_count(telegram_in_bench_poll()), 0);
}

static void t_telegram_in_stopped_invalid_reason_ignored(ctest_t *test) {
    sources_stopped event = {.call = 1, .http_status = 409, .reason = 3, .channel = 1};
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_STOPPED, &event, sizeof event));
    CHECK(test, !telegram_in_stopped(telegram_in_bench_poll(), NULL));
    telegram_in_refusal_enabled_check_runs(test);
}

static void t_telegram_in_stopped_wrong_channel_ignored(ctest_t *test) {
    sources_stopped event = {.call = 1, .http_status = 409, .reason = 1, .channel = 2};
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_STOPPED, &event, sizeof event));
    CHECK(test, !telegram_in_stopped(telegram_in_bench_poll(), NULL));
    telegram_in_refusal_enabled_check_runs(test);
}

static void t_telegram_in_outcall_done_wrong_service_ignored(ctest_t *test) {
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_done_service(SOURCES_SERVICE_REVIEWS, OUTCALL_OUTCOME_OK, 0));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_CLOCK_WAKE), 0);
    CHECK(test, telegram_in_in_flight(telegram_in_bench_poll()));
}

static void t_telegram_in_offset_advanced_negative_ignored(ctest_t *test) {
    sources_offset_advanced advanced = {.offset = 5, .call = 1};
    sources_offset_advanced negative = {.offset = -1, .call = 1};
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_OFFSET_ADVANCED, &advanced, sizeof advanced));
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 5);
    CHECK(test, telegram_in_bench_fold_raw(SOURCES_OFFSET_ADVANCED, &negative, sizeof negative));
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 5);
}

CTEST_SUITE("telegram_in_refusal_settings",
            {"settings_wrong_channel_ignored", t_telegram_in_settings_wrong_channel_ignored},
            {"settings_period_below_min_ignored", t_telegram_in_settings_period_below_min_ignored},
            {"settings_period_above_max_ignored", t_telegram_in_settings_period_above_max_ignored},
            {"settings_timeout_above_max_ignored", t_telegram_in_settings_timeout_above_max_ignored},
            {"settings_limit_below_min_ignored", t_telegram_in_settings_limit_below_min_ignored},
            {"settings_limit_above_max_ignored", t_telegram_in_settings_limit_above_max_ignored},
            {"enabled_wrong_channel_ignored", t_telegram_in_enabled_wrong_channel_ignored},
            {"enabled_above_one_ignored", t_telegram_in_enabled_above_one_ignored},
            {"enabled_reserved_nonzero_unreachable", t_telegram_in_enabled_reserved_nonzero_unreachable},
            {"enabled_zero_disables_polling", t_telegram_in_enabled_zero_disables_polling},
            {"chat_added_wrong_channel_ignored", t_telegram_in_chat_added_wrong_channel_ignored},
            {"chat_added_zero_hash_ignored", t_telegram_in_chat_added_zero_hash_ignored},
            {"chat_added_duplicate_ignored", t_telegram_in_chat_added_duplicate_ignored},
            {"chat_removed_wrong_channel_ignored", t_telegram_in_chat_removed_wrong_channel_ignored},
            {"chat_removed_absent_hash_ignored", t_telegram_in_chat_removed_absent_hash_ignored},
            {"stopped_invalid_reason_ignored", t_telegram_in_stopped_invalid_reason_ignored},
            {"stopped_wrong_channel_ignored", t_telegram_in_stopped_wrong_channel_ignored},
            {"outcall_done_wrong_service_ignored", t_telegram_in_outcall_done_wrong_service_ignored},
            {"offset_advanced_negative_ignored", t_telegram_in_offset_advanced_negative_ignored})
