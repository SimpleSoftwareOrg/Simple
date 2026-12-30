#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_audit_support.h"

typedef struct telegram_send_audit_driver_expect {
    uint8_t driver_outcome;
    uint8_t exchanged;
    uint8_t result_outcome;
    uint8_t result_exchanged;
    uint8_t ended_outcome;
    uint8_t ended_reason;
} telegram_send_audit_driver_expect;

static void telegram_send_audit_answered_case(ctest_t *test, bool exchanged) {
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    sources_send_ended ended;
    memset(&spec, 0, sizeof spec);
    spec.status = 200U;
    spec.driver_outcome = TELEGRAM_SEND_DRIVER_ANSWERED;
    spec.exchanged = exchanged ? 1U : 0U;
    spec.body = (const unsigned char *)"{\"ok\":true,\"result\":{\"message_id\":1}}";
    spec.body_len = (uint32_t)strlen((const char *)spec.body);
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    CHECK(test, (result.outcome == 0U) & (result.exchanged == (exchanged ? 1U : 0U)) &
               (result.http_status == 200U));
    CHECK(test, telegram_send_audit_finish_result(&item, &result, &ended));
    CHECK(test, (ended.outcome == 1U) & (ended.http_status == 200U));
}

static void telegram_send_audit_driver_case(ctest_t *test,
                                            const telegram_send_audit_driver_expect *expect) {
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    sources_send_ended ended;
    memset(&spec, 0, sizeof spec);
    spec.body = (const unsigned char *)"{\"ok\":false,\"description\":\"far-secret-text\"}";
    spec.body_len = (uint32_t)strlen((const char *)spec.body);
    spec.driver_outcome = expect->driver_outcome;
    spec.exchanged = expect->exchanged;
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    CHECK(test, telegram_send_bench_all_outputs_lack("far-secret-text"));
    CHECK(test, (result.outcome == expect->result_outcome) & (result.exchanged == expect->result_exchanged) &
               (result.http_status == 0U));
    CHECK(test, telegram_send_audit_finish_result(&item, &result, &ended));
    CHECK(test, (ended.outcome == expect->ended_outcome) & (ended.reason == expect->ended_reason) &
               (ended.http_status == 0U));
}

static void telegram_send_audit_driver_unknown_case(ctest_t *test) {
    telegram_send_item item;
    outcall_answered_blobs head;
    outcall_result result;
    telegram_send_done_arg done_arg;
    CHECK(test, telegram_send_audit_start_default(&item));
    memset(&head, 0, sizeof head);
    head.go_seq = item.go_seq;
    head.outcome = 11U;
    head.exchanged = 1U;
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_audit_step_answered(&head, NULL, 0U, true));
    CHECK(test, telegram_send_audit_last_result(&result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK(test, (result.outcome == 4U) & (result.exchanged == 1U) & (result.http_status == 0U) &
               (done_arg.unk_reason == 4U) & (telegram_send_audit_output_count() == 1U));
    CHECK(test, telegram_send_audit_state_unchanged());
}

static void t_tg_send_audit_driver_key_not_given_never_left(ctest_t *test) {
    for (uint8_t driver = 12U; driver <= 13U; driver++) {
        telegram_send_audit_driver_expect expect = {
            .driver_outcome = driver, .exchanged = 0U, .result_outcome = 1U, .result_exchanged = 0U,
            .ended_outcome = 2U, .ended_reason = 4U};
        telegram_send_audit_driver_case(test, &expect);
    }
}

static void t_tg_send_audit_driver_unreachable_before_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 1U, .exchanged = 0U, .result_outcome = 2U, .result_exchanged = 0U,
        .ended_outcome = 2U, .ended_reason = 2U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_unreachable_after_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 1U, .exchanged = 1U, .result_outcome = 2U, .result_exchanged = 1U,
        .ended_outcome = 3U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_tls_before_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 2U, .exchanged = 0U, .result_outcome = 2U, .result_exchanged = 0U,
        .ended_outcome = 2U, .ended_reason = 2U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_tls_after_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 2U, .exchanged = 1U, .result_outcome = 2U, .result_exchanged = 1U,
        .ended_outcome = 3U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_timeout_before_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 3U, .exchanged = 0U, .result_outcome = 3U, .result_exchanged = 0U,
        .ended_outcome = 2U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_timeout_after_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 3U, .exchanged = 1U, .result_outcome = 3U, .result_exchanged = 1U,
        .ended_outcome = 3U, .ended_reason = 3U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_too_large_before_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 4U, .exchanged = 0U, .result_outcome = 5U, .result_exchanged = 0U,
        .ended_outcome = 3U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_too_large_after_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 4U, .exchanged = 1U, .result_outcome = 5U, .result_exchanged = 1U,
        .ended_outcome = 3U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_bad_answer_before_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 5U, .exchanged = 0U, .result_outcome = 4U, .result_exchanged = 0U,
        .ended_outcome = 3U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_bad_answer_after_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 5U, .exchanged = 1U, .result_outcome = 4U, .result_exchanged = 1U,
        .ended_outcome = 3U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_no_secret_before_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 6U, .exchanged = 0U, .result_outcome = 8U, .result_exchanged = 0U,
        .ended_outcome = 2U, .ended_reason = 3U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_no_secret_after_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 6U, .exchanged = 1U, .result_outcome = 8U, .result_exchanged = 0U,
        .ended_outcome = 2U, .ended_reason = 3U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_busy_before_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 7U, .exchanged = 0U, .result_outcome = 1U, .result_exchanged = 0U,
        .ended_outcome = 2U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_busy_after_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 7U, .exchanged = 1U, .result_outcome = 1U, .result_exchanged = 0U,
        .ended_outcome = 2U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_no_room_before_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 8U, .exchanged = 0U, .result_outcome = 5U, .result_exchanged = 0U,
        .ended_outcome = 3U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_no_room_after_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 8U, .exchanged = 1U, .result_outcome = 5U, .result_exchanged = 1U,
        .ended_outcome = 3U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_again_before_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 9U, .exchanged = 0U, .result_outcome = 9U, .result_exchanged = 0U,
        .ended_outcome = 3U, .ended_reason = 1U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_again_after_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 9U, .exchanged = 1U, .result_outcome = 9U, .result_exchanged = 1U,
        .ended_outcome = 3U, .ended_reason = 1U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_bad_blob_before_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 10U, .exchanged = 0U, .result_outcome = 1U, .result_exchanged = 0U,
        .ended_outcome = 2U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_bad_blob_after_exchanged(ctest_t *test) {
    telegram_send_audit_driver_expect expect = {
        .driver_outcome = 10U, .exchanged = 1U, .result_outcome = 1U, .result_exchanged = 0U,
        .ended_outcome = 2U, .ended_reason = 4U};
    telegram_send_audit_driver_case(test, &expect);
}

static void t_tg_send_audit_driver_outcome_above_10_stored(ctest_t *test) {
    telegram_send_audit_driver_unknown_case(test);
}

static void t_tg_send_audit_driver_answered_before_exchanged(ctest_t *test) {
    telegram_send_audit_answered_case(test, false);
}

static void t_tg_send_audit_driver_answered_after_exchanged(ctest_t *test) {
    telegram_send_audit_answered_case(test, true);
}

CTEST_SUITE("telegram_send_audit_driver",
            {"key_not_given_never_left", t_tg_send_audit_driver_key_not_given_never_left},
            {"driver_unreachable_before_exchanged", t_tg_send_audit_driver_unreachable_before_exchanged},
            {"driver_unreachable_after_exchanged", t_tg_send_audit_driver_unreachable_after_exchanged},
            {"driver_tls_before_exchanged", t_tg_send_audit_driver_tls_before_exchanged},
            {"driver_tls_after_exchanged", t_tg_send_audit_driver_tls_after_exchanged},
            {"driver_timeout_before_exchanged", t_tg_send_audit_driver_timeout_before_exchanged},
            {"driver_timeout_after_exchanged", t_tg_send_audit_driver_timeout_after_exchanged},
            {"driver_too_large_before_exchanged", t_tg_send_audit_driver_too_large_before_exchanged},
            {"driver_too_large_after_exchanged", t_tg_send_audit_driver_too_large_after_exchanged},
            {"driver_bad_answer_before_exchanged", t_tg_send_audit_driver_bad_answer_before_exchanged},
            {"driver_bad_answer_after_exchanged", t_tg_send_audit_driver_bad_answer_after_exchanged},
            {"driver_no_secret_before_exchanged", t_tg_send_audit_driver_no_secret_before_exchanged},
            {"driver_no_secret_after_exchanged", t_tg_send_audit_driver_no_secret_after_exchanged},
            {"driver_busy_before_exchanged", t_tg_send_audit_driver_busy_before_exchanged},
            {"driver_busy_after_exchanged", t_tg_send_audit_driver_busy_after_exchanged},
            {"driver_no_room_before_exchanged", t_tg_send_audit_driver_no_room_before_exchanged},
            {"driver_no_room_after_exchanged", t_tg_send_audit_driver_no_room_after_exchanged},
            {"driver_again_before_exchanged", t_tg_send_audit_driver_again_before_exchanged},
            {"driver_again_after_exchanged", t_tg_send_audit_driver_again_after_exchanged},
            {"driver_bad_blob_before_exchanged", t_tg_send_audit_driver_bad_blob_before_exchanged},
            {"driver_bad_blob_after_exchanged", t_tg_send_audit_driver_bad_blob_after_exchanged},
            {"driver_outcome_above_10_stored", t_tg_send_audit_driver_outcome_above_10_stored},
            {"driver_answered_before_exchanged", t_tg_send_audit_driver_answered_before_exchanged},
            {"driver_answered_after_exchanged", t_tg_send_audit_driver_answered_after_exchanged})
