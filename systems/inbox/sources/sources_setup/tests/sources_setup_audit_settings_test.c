#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

typedef struct sources_setup_audit_settings_row {
    const char *args;
    const char *reply;
    uint8_t outcome;
    uint8_t reserved[7];
} sources_setup_audit_settings_row;

static sources_setup_bench sources_setup_audit_settings_bench;
static char sources_setup_audit_settings_text[1024];

static bool sources_setup_audit_settings_row_apply(ctest_t *test, const sources_setup_audit_settings_row *row,
                                                   uint16_t tool) {
    sources_setup_audit_case spec = {.tool = tool, .outcome = row->outcome, .args = row->args, .reply = row->reply};
    return sources_setup_audit_refuse(test, &sources_setup_audit_settings_bench, &spec);
}

static bool sources_setup_audit_settings_allowed(ctest_t *test, const char *args) {
    call_reply fixed;
    sources_setup_viewed viewed;
    CHECK(test, sources_setup_audit_call(&sources_setup_audit_settings_bench, 3U, args));
    CHECK(test, sources_setup_audit_last_reply(&sources_setup_audit_settings_bench, &fixed,
                                               sources_setup_audit_settings_text,
                                               sizeof sources_setup_audit_settings_text));
    CHECK_EQ_U64(test, fixed.is_error, 0U);
    CHECK_EQ_STR(test, sources_setup_audit_settings_text, "Updated source settings.\n");
    CHECK(test, sources_setup_audit_last_viewed(&sources_setup_audit_settings_bench, &viewed));
    CHECK_EQ_U64(test, viewed.outcome, 1U);
    CHECK_EQ_U64(test, viewed.action, 2U);
    CHECK_EQ_U64(test, viewed.items, 1U);
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&sources_setup_audit_settings_bench,
                                                      SOURCES_SETUP_VIEWED), 1U);
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&sources_setup_audit_settings_bench,
                                                      SOURCES_CALL_REPLY), 1U);
    return true;
}

static void sources_setup_audit_t_settings_unknown_key_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"telegram\"}", .reply = "Invalid: unknown or duplicate argument.\n",
         .outcome = 4U},
        {.args = "{\"bogus\":1}", .reply = "Invalid: unknown or duplicate argument.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 2U));
    }
}

static void sources_setup_audit_t_settings_duplicate_key_malformed(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"bogus\":1,\"bogus\":2}", .reply = "Invalid: malformed JSON arguments.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[0], 2U));
}

static void sources_setup_audit_t_source_set_unknown_key_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"telegram\",\"bogus\":1}", .reply = "Invalid: unknown or duplicate argument.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[0], 3U));
}

static void sources_setup_audit_t_source_set_duplicate_key_malformed(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"telegram\",\"source\":\"reviews\"}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"enabled\":true,\"enabled\":false}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"period_s\":60,\"period_s\":61}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"timeout_s\":5,\"timeout_s\":6}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"limit\":10,\"limit\":11}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"reviews\",\"cold_start_days\":7,\"cold_start_days\":8}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"dm_window_s\":10,\"dm_window_s\":11}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"comment_window_s\":10,\"comment_window_s\":11}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"rate_per_hour\":120,\"rate_per_hour\":121}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"max_text_bytes\":1024,\"max_text_bytes\":1025}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_source_set_missing_source_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{}", .reply = "Refused: invalid source name.\n", .outcome = 4U},
        {.args = "{\"enabled\":true}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_source_set_source_wrong_type_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":1}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U},
        {.args = "{\"source\":true}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U},
        {.args = "{\"source\":null}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_source_set_unknown_source_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"bogus\"}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"Telegram\"}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_source_set_missing_optional_fields_noop(ctest_t *test) {
    static const char *const inputs[] = {
        "{\"source\":\"telegram\"}", "{\"source\":\"reviews\"}",
        "{\"source\":\"hooks\"}", "{\"source\":\"submit\"}"};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof inputs / sizeof inputs[0]; index++) {
        CHECK(test, sources_setup_audit_save(&sources_setup_audit_settings_bench));
        CHECK(test, sources_setup_audit_settings_allowed(test, inputs[index]));
        CHECK(test, sources_setup_audit_only_reply_viewed(&sources_setup_audit_settings_bench));
        CHECK(test, sources_setup_audit_unchanged(&sources_setup_audit_settings_bench));
    }
}

static void sources_setup_audit_t_source_set_enabled_wrong_type_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"telegram\",\"enabled\":1}",
         .reply = "Refused: enabled must be a boolean.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"enabled\":\"true\"}",
         .reply = "Refused: enabled must be a boolean.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"enabled\":null}",
         .reply = "Refused: enabled must be a boolean.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_source_set_bound_wrong_type_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"telegram\",\"period_s\":\"60\"}",
         .reply = "Refused: invalid source setting.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"timeout_s\":\"5\"}",
         .reply = "Refused: invalid source setting.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"limit\":\"10\"}",
         .reply = "Refused: invalid source setting.\n", .outcome = 4U},
        {.args = "{\"source\":\"reviews\",\"period_s\":\"3600\"}",
         .reply = "Refused: invalid source setting.\n", .outcome = 4U},
        {.args = "{\"source\":\"reviews\",\"cold_start_days\":\"7\"}",
         .reply = "Refused: invalid source setting.\n", .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"dm_window_s\":\"10\"}",
         .reply = "Refused: invalid source setting.\n", .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"comment_window_s\":\"10\"}",
         .reply = "Refused: invalid source setting.\n", .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"rate_per_hour\":\"120\"}",
         .reply = "Refused: invalid source setting.\n", .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"max_text_bytes\":\"1024\"}",
         .reply = "Refused: invalid source setting.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_telegram_period_s_out_of_bounds_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"telegram\",\"period_s\":9}",
         .reply = "Refused: period_s must be between 10 and 86400.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"period_s\":86401}",
         .reply = "Refused: period_s must be between 10 and 86400.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_telegram_timeout_s_out_of_bounds_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"telegram\",\"timeout_s\":-1}",
         .reply = "Refused: invalid source setting.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"timeout_s\":61}",
         .reply = "Refused: timeout_s must be between 0 and 60.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_telegram_limit_out_of_bounds_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"telegram\",\"limit\":0}",
         .reply = "Refused: limit must be between 1 and 64.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"limit\":65}",
         .reply = "Refused: limit must be between 1 and 64.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_reviews_period_s_out_of_bounds_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"reviews\",\"period_s\":59}",
         .reply = "Refused: period_s must be between 60 and 86400.\n", .outcome = 4U},
        {.args = "{\"source\":\"reviews\",\"period_s\":86401}",
         .reply = "Refused: period_s must be between 60 and 86400.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_reviews_cold_start_days_out_of_bounds_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"reviews\",\"cold_start_days\":-1}",
         .reply = "Refused: invalid source setting.\n", .outcome = 4U},
        {.args = "{\"source\":\"reviews\",\"cold_start_days\":91}",
         .reply = "Refused: cold_start_days must be between 0 and 90.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_hooks_dm_window_s_out_of_bounds_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"hooks\",\"dm_window_s\":0}",
         .reply = "Refused: dm_window_s must be between 1 and 31536000.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"dm_window_s\":31536001}",
         .reply = "Refused: dm_window_s must be between 1 and 31536000.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_hooks_comment_window_s_out_of_bounds_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"hooks\",\"comment_window_s\":0}",
         .reply = "Refused: comment_window_s must be between 1 and 31536000.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"comment_window_s\":31536001}",
         .reply = "Refused: comment_window_s must be between 1 and 31536000.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_submit_rate_per_hour_out_of_bounds_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"submit\",\"rate_per_hour\":0}",
         .reply = "Refused: rate_per_hour must be between 1 and 256.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"rate_per_hour\":257}",
         .reply = "Refused: rate_per_hour must be between 1 and 256.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_submit_max_text_bytes_out_of_bounds_refused(ctest_t *test) {
    static const sources_setup_audit_settings_row rows[] = {
        {.args = "{\"source\":\"submit\",\"max_text_bytes\":0}",
         .reply = "Refused: max_text_bytes must be between 1 and 1048576.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"max_text_bytes\":1048577}",
         .reply = "Refused: max_text_bytes must be between 1 and 1048576.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, sources_setup_audit_settings_row_apply(test, &rows[index], 3U));
    }
}

static void sources_setup_audit_t_telegram_bounds_accepted(ctest_t *test) {
    sources_settings_set settings;
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    CHECK(test, sources_setup_audit_settings_allowed(test, "{\"source\":\"telegram\",\"period_s\":10,\"timeout_s\":0,\"limit\":1}"));
    CHECK(test, telegram_in_poll_settings(sources_setup_bench_telegram(), &settings));
    CHECK_EQ_U64(test, settings.period_s, 10U);
    CHECK_EQ_U64(test, settings.timeout_s, 0U);
    CHECK_EQ_U64(test, settings.limit, 1U);
    CHECK(test, sources_setup_audit_settings_allowed(test, "{\"source\":\"telegram\",\"period_s\":86400,\"timeout_s\":60,\"limit\":64}"));
    CHECK(test, telegram_in_poll_settings(sources_setup_bench_telegram(), &settings));
    CHECK_EQ_U64(test, settings.period_s, 86400U);
    CHECK_EQ_U64(test, settings.timeout_s, 60U);
    CHECK_EQ_U64(test, settings.limit, 64U);
}

static void sources_setup_audit_t_reviews_bounds_accepted(ctest_t *test) {
    sources_reviews_settings settings;
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    CHECK(test, sources_setup_audit_settings_allowed(test, "{\"source\":\"reviews\",\"period_s\":60,\"cold_start_days\":0}"));
    CHECK(test, reviews_in_poll_settings(sources_setup_bench_reviews(), &settings));
    CHECK_EQ_U64(test, settings.period_s, 60U);
    CHECK_EQ_U64(test, settings.cold_start_days, 0U);
    CHECK(test, sources_setup_audit_settings_allowed(test, "{\"source\":\"reviews\",\"period_s\":86400,\"cold_start_days\":90}"));
    CHECK(test, reviews_in_poll_settings(sources_setup_bench_reviews(), &settings));
    CHECK_EQ_U64(test, settings.period_s, 86400U);
    CHECK_EQ_U64(test, settings.cold_start_days, 90U);
}

static void sources_setup_audit_t_hooks_bounds_accepted(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    CHECK(test, sources_setup_audit_settings_allowed(test, "{\"source\":\"hooks\",\"dm_window_s\":1,\"comment_window_s\":1}"));
    CHECK_EQ_U64(test, hooks_in_dm_window_s(sources_setup_bench_hooks()), 1U);
    CHECK_EQ_U64(test, hooks_in_comment_window_s(sources_setup_bench_hooks()), 1U);
    CHECK(test, sources_setup_audit_settings_allowed(test, "{\"source\":\"hooks\",\"dm_window_s\":31536000,\"comment_window_s\":31536000}"));
    CHECK_EQ_U64(test, hooks_in_dm_window_s(sources_setup_bench_hooks()), 31536000U);
    CHECK_EQ_U64(test, hooks_in_comment_window_s(sources_setup_bench_hooks()), 31536000U);
}

static void sources_setup_audit_t_submit_bounds_accepted(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    CHECK(test, sources_setup_audit_settings_allowed(test, "{\"source\":\"submit\",\"rate_per_hour\":1,\"max_text_bytes\":1}"));
    CHECK_EQ_U64(test, submit_ask_rate_limit(sources_setup_bench_submit()), 1U);
    CHECK_EQ_U64(test, submit_ask_max_text_bytes(sources_setup_bench_submit()), 1U);
    CHECK(test, sources_setup_audit_settings_allowed(test, "{\"source\":\"submit\",\"rate_per_hour\":256,\"max_text_bytes\":1048576}"));
    CHECK_EQ_U64(test, submit_ask_rate_limit(sources_setup_bench_submit()), 256U);
    CHECK_EQ_U64(test, submit_ask_max_text_bytes(sources_setup_bench_submit()), 1048576U);
}

static void sources_setup_audit_t_enabled_with_invalid_bound_refused_without_state_change(ctest_t *test) {
    call_reply fixed;
    sources_setup_viewed viewed;
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_settings_bench));
    CHECK(test, sources_setup_audit_save(&sources_setup_audit_settings_bench));
    CHECK(test, sources_setup_audit_call(&sources_setup_audit_settings_bench, 3U,
                                         "{\"source\":\"telegram\",\"enabled\":false,\"period_s\":9}"));
    CHECK(test, sources_setup_audit_last_reply(&sources_setup_audit_settings_bench, &fixed,
                                               sources_setup_audit_settings_text,
                                               sizeof sources_setup_audit_settings_text));
    CHECK_EQ_U64(test, fixed.is_error, 1U);
    CHECK_EQ_STR(test, sources_setup_audit_settings_text, "Refused: period_s must be between 10 and 86400.\n");
    CHECK(test, sources_setup_audit_last_viewed(&sources_setup_audit_settings_bench, &viewed));
    CHECK_EQ_U64(test, viewed.outcome, 4U);
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&sources_setup_audit_settings_bench,
                                                      SOURCES_SOURCE_ENABLED_SET), 0U);
    CHECK(test, sources_setup_source_enabled(sources_setup_bench_config(), 1U));
    CHECK(test, sources_setup_audit_unchanged(&sources_setup_audit_settings_bench));
}

CTEST_SUITE("sources_setup_audit_settings",
            {"settings_unknown_key_refused", sources_setup_audit_t_settings_unknown_key_refused},
            {"settings_duplicate_key_malformed", sources_setup_audit_t_settings_duplicate_key_malformed},
            {"source_set_unknown_key_refused", sources_setup_audit_t_source_set_unknown_key_refused},
            {"source_set_duplicate_key_malformed", sources_setup_audit_t_source_set_duplicate_key_malformed},
            {"source_set_missing_source_refused", sources_setup_audit_t_source_set_missing_source_refused},
            {"source_set_source_wrong_type_refused", sources_setup_audit_t_source_set_source_wrong_type_refused},
            {"source_set_unknown_source_refused", sources_setup_audit_t_source_set_unknown_source_refused},
            {"source_set_missing_optional_fields_noop", sources_setup_audit_t_source_set_missing_optional_fields_noop},
            {"source_set_enabled_wrong_type_refused", sources_setup_audit_t_source_set_enabled_wrong_type_refused},
            {"source_set_bound_wrong_type_refused", sources_setup_audit_t_source_set_bound_wrong_type_refused},
            {"telegram_period_s_out_of_bounds_refused", sources_setup_audit_t_telegram_period_s_out_of_bounds_refused},
            {"telegram_timeout_s_out_of_bounds_refused", sources_setup_audit_t_telegram_timeout_s_out_of_bounds_refused},
            {"telegram_limit_out_of_bounds_refused", sources_setup_audit_t_telegram_limit_out_of_bounds_refused},
            {"reviews_period_s_out_of_bounds_refused", sources_setup_audit_t_reviews_period_s_out_of_bounds_refused},
            {"reviews_cold_start_days_out_of_bounds_refused",
             sources_setup_audit_t_reviews_cold_start_days_out_of_bounds_refused},
            {"hooks_dm_window_s_out_of_bounds_refused", sources_setup_audit_t_hooks_dm_window_s_out_of_bounds_refused},
            {"hooks_comment_window_s_out_of_bounds_refused",
             sources_setup_audit_t_hooks_comment_window_s_out_of_bounds_refused},
            {"submit_rate_per_hour_out_of_bounds_refused", sources_setup_audit_t_submit_rate_per_hour_out_of_bounds_refused},
            {"submit_max_text_bytes_out_of_bounds_refused",
             sources_setup_audit_t_submit_max_text_bytes_out_of_bounds_refused},
            {"telegram_bounds_accepted", sources_setup_audit_t_telegram_bounds_accepted},
            {"reviews_bounds_accepted", sources_setup_audit_t_reviews_bounds_accepted},
            {"hooks_bounds_accepted", sources_setup_audit_t_hooks_bounds_accepted},
            {"submit_bounds_accepted", sources_setup_audit_t_submit_bounds_accepted},
            {"enabled_with_invalid_bound_refused_without_state_change",
             sources_setup_audit_t_enabled_with_invalid_bound_refused_without_state_change})
