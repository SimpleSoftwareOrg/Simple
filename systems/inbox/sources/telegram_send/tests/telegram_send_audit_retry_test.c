#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_audit_support.h"

static void telegram_send_audit_status_case(ctest_t *test, uint16_t status,
                                            uint8_t expect_result_outcome, uint8_t expect_reason) {
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    sources_send_ended ended;
    telegram_send_audit_inline_spec(&spec, status, "{\"ok\":false,\"description\":\"far-secret-text\"}", 0U);
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    CHECK(test, telegram_send_bench_all_outputs_lack("far-secret-text"));
    CHECK(test, (result.outcome == expect_result_outcome) & (result.http_status == status) &
               (result.exchanged == 1U));
    CHECK(test, telegram_send_audit_finish_result(&item, &result, &ended));
    CHECK(test, (ended.outcome == 2U) & (ended.reason == expect_reason) & (ended.http_status == status) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 0U));
}

static void telegram_send_audit_5xx_case(ctest_t *test, uint16_t status) {
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    telegram_send_done_arg done_arg;
    sources_send_ended ended;
    telegram_send_audit_inline_spec(&spec, status, "{\"ok\":false,\"description\":\"far-secret-text\"}", 0U);
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    CHECK(test, telegram_send_bench_all_outputs_lack("far-secret-text"));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK(test, (result.outcome == 9U) & (result.http_status == status) & (result.exchanged == 1U) &
               (done_arg.unk_reason == 4U));
    CHECK(test, telegram_send_audit_finish_result(&item, &result, &ended));
    CHECK(test, (ended.outcome == 3U) & (ended.reason == 4U) & (ended.http_status == status));
}

static void telegram_send_audit_429_zero_case(ctest_t *test, const char *json, uint32_t header) {
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    sources_send_ended ended;
    telegram_send_audit_inline_spec(&spec, 429U, json, header);
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    CHECK(test, (result.outcome == 7U) & (result.retry_after_s == 0U) & (result.http_status == 429U) &
               (result.exchanged == 1U));
    CHECK(test, telegram_send_audit_finish_result(&item, &result, &ended));
    CHECK(test, (ended.outcome == 2U) & (ended.reason == 1U) & (ended.http_status == 429U) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 0U));
}

static void telegram_send_audit_429_retry_case(ctest_t *test, const char *json, uint32_t header,
                                               uint32_t expect_retry) {
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    telegram_send_audit_inline_spec(&spec, 429U, json, header);
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    CHECK(test, (result.outcome == 7U) & (result.retry_after_s == expect_retry) & (result.http_status == 429U) &
               (result.exchanged == 1U));
}

static void telegram_send_audit_setup_429(ctest_t *test, sources_send_wanted *out_wanted) {
    CHECK(test, telegram_send_bench_open());
    CHECK(test, telegram_send_bench_tick(TELEGRAM_SEND_BENCH_BASE_S));
    telegram_send_bench_make_wanted(0x44U, 30U, 12U, out_wanted);
    CHECK(test, telegram_send_bench_send_wanted(out_wanted));
}

static bool telegram_send_audit_429_round(ctest_t *test, const uint8_t reply_id[16],
                                          outcall_result *out_result) {
    const telegram_send_item *item = telegram_send_find_reply(telegram_send_bench_book(), reply_id);
    CHECK(test, item != NULL);
    if (item == NULL) return false;
    CHECK(test, telegram_send_bench_go_for(item));
    CHECK(test, telegram_send_bench_answer_inline(
                    429U, "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":3600}}",
                    0U, item->go_seq));
    return telegram_send_audit_last_result(out_result);
}

static void telegram_send_audit_third_429_attempt_case(ctest_t *test) {
    sources_send_wanted wanted;
    sources_send_ended ended;
    outcall_result result;
    telegram_send_audit_setup_429(test, &wanted);
    for (uint32_t attempt = 1U; attempt <= 3U; attempt++) {
        CHECK(test, telegram_send_audit_429_round(test, wanted.reply_id, &result));
        CHECK(test, (result.outcome == 7U) & (result.retry_after_s == 3600U));
        if (attempt < 3U) {
            (void)telegram_send_audit_send_done(telegram_send_find_reply(telegram_send_bench_book(),
                                                                               wanted.reply_id), &result);
            CHECK(test, (telegram_send_bench_count_kind(SOURCES_SEND_ENDED) == 0U) &
                       (telegram_send_bench_count_kind(SOURCES_CLOCK_WAKE) == 1U));
            CHECK(test, telegram_send_bench_tick(TELEGRAM_SEND_BENCH_BASE_S + attempt * 3600U));
        } else {
            CHECK(test, telegram_send_audit_finish_result(telegram_send_find_reply(telegram_send_bench_book(),
                                                                                   wanted.reply_id),
                                                          &result, &ended));
        }
    }
    CHECK(test, (ended.outcome == 2U) & (ended.reason == 1U) & (ended.http_status == 429U));
}

static void t_tg_send_audit_429_header_retry_after_0(ctest_t *test) {
    telegram_send_audit_429_zero_case(test, "{\"ok\":false,\"error_code\":429}", 0U);
}
static void t_tg_send_audit_429_header_retry_after_1(ctest_t *test) {
    telegram_send_audit_429_retry_case(test, "{\"ok\":false,\"error_code\":429}", 1U, 1U);
}
static void t_tg_send_audit_429_header_retry_after_3600(ctest_t *test) {
    telegram_send_audit_429_retry_case(test, "{\"ok\":false,\"error_code\":429}", 3600U, 3600U);
}
static void t_tg_send_audit_429_header_retry_after_3601(ctest_t *test) {
    telegram_send_audit_429_retry_case(test, "{\"ok\":false,\"error_code\":429}", 3601U, 3600U);
}
static void t_tg_send_audit_429_parameters_retry_after_0(ctest_t *test) {
    telegram_send_audit_429_zero_case(
        test, "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":0}}", 0U);
}
static void t_tg_send_audit_429_parameters_retry_after_1(ctest_t *test) {
    telegram_send_audit_429_retry_case(
        test, "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":1}}", 0U, 1U);
}
static void t_tg_send_audit_429_parameters_retry_after_3600(ctest_t *test) {
    telegram_send_audit_429_retry_case(
        test, "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":3600}}", 0U, 3600U);
}
static void t_tg_send_audit_429_parameters_retry_after_3601(ctest_t *test) {
    telegram_send_audit_429_retry_case(
        test, "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":3601}}", 0U, 3600U);
}
static void t_tg_send_audit_429_without_retry_after_anywhere(ctest_t *test) {
    telegram_send_audit_429_zero_case(test, "{\"ok\":false,\"error_code\":429,\"description\":\"x\"}", 0U);
}
static void t_tg_send_audit_third_429_attempt_ends_failed_refused(ctest_t *test) {
    telegram_send_audit_third_429_attempt_case(test);
}
static void t_tg_send_audit_http_400_refused(ctest_t *test) {
    telegram_send_audit_status_case(test, 400U, 1U, 1U);
}
static void t_tg_send_audit_http_401_bad_config(ctest_t *test) {
    telegram_send_audit_status_case(test, 401U, 6U, 3U);
}
static void t_tg_send_audit_http_403_bad_config(ctest_t *test) {
    telegram_send_audit_status_case(test, 403U, 6U, 3U);
}
static void t_tg_send_audit_http_404_refused(ctest_t *test) {
    telegram_send_audit_status_case(test, 404U, 1U, 1U);
}
static void t_tg_send_audit_http_406_refused(ctest_t *test) {
    telegram_send_audit_status_case(test, 406U, 1U, 1U);
}
static void t_tg_send_audit_http_413_too_large_refused(ctest_t *test) {
    telegram_send_audit_status_case(test, 413U, 5U, 1U);
}
static void t_tg_send_audit_http_415_refused(ctest_t *test) {
    telegram_send_audit_status_case(test, 415U, 1U, 1U);
}
static void t_tg_send_audit_http_422_refused(ctest_t *test) {
    telegram_send_audit_status_case(test, 422U, 1U, 1U);
}
static void t_tg_send_audit_http_500_unknown(ctest_t *test) {
    telegram_send_audit_5xx_case(test, 500U);
}
static void t_tg_send_audit_http_599_unknown(ctest_t *test) {
    telegram_send_audit_5xx_case(test, 599U);
}

CTEST_SUITE("telegram_send_audit_retry",
            {"429_header_retry_after_0", t_tg_send_audit_429_header_retry_after_0},
            {"429_header_retry_after_1", t_tg_send_audit_429_header_retry_after_1},
            {"429_header_retry_after_3600", t_tg_send_audit_429_header_retry_after_3600},
            {"429_header_retry_after_3601", t_tg_send_audit_429_header_retry_after_3601},
            {"429_parameters_retry_after_0", t_tg_send_audit_429_parameters_retry_after_0},
            {"429_parameters_retry_after_1", t_tg_send_audit_429_parameters_retry_after_1},
            {"429_parameters_retry_after_3600", t_tg_send_audit_429_parameters_retry_after_3600},
            {"429_parameters_retry_after_3601", t_tg_send_audit_429_parameters_retry_after_3601},
            {"429_without_retry_after_anywhere", t_tg_send_audit_429_without_retry_after_anywhere},
            {"third_429_attempt_ends_failed_refused", t_tg_send_audit_third_429_attempt_ends_failed_refused},
            {"http_400_refused", t_tg_send_audit_http_400_refused},
            {"http_401_bad_config", t_tg_send_audit_http_401_bad_config},
            {"http_403_bad_config", t_tg_send_audit_http_403_bad_config},
            {"http_404_refused", t_tg_send_audit_http_404_refused},
            {"http_406_refused", t_tg_send_audit_http_406_refused},
            {"http_413_too_large_refused", t_tg_send_audit_http_413_too_large_refused},
            {"http_415_refused", t_tg_send_audit_http_415_refused},
            {"http_422_refused", t_tg_send_audit_http_422_refused},
            {"http_500_unknown", t_tg_send_audit_http_500_unknown},
            {"http_599_unknown", t_tg_send_audit_http_599_unknown}
)
