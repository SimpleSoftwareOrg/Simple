#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_audit_support.h"

static void telegram_send_audit_answered_layout_case(ctest_t *test, uint32_t body_bytes, uint16_t plain_bytes) {
    telegram_send_item item;
    outcall_answered_blobs head;
    CHECK(test, telegram_send_audit_start_default(&item));
    memset(&head, 0, sizeof head);
    head.go_seq = item.go_seq;
    head.status = 200U;
    head.outcome = TELEGRAM_SEND_DRIVER_ANSWERED;
    head.exchanged = 1U;
    head.body_bytes = body_bytes;
    head.plain_bytes_1 = plain_bytes;
    telegram_send_audit_mark_state();
    CHECK(test, !telegram_send_audit_step_answered(&head, (const unsigned char *)"{}", 2U, true));
    CHECK(test, (telegram_send_bench_count_kind(SOURCES_OUTCALL_RESULT) == 0U) &
               telegram_send_audit_state_unchanged());
}

static void t_tg_send_audit_answered_missing_blob_falls_back(ctest_t *test) {
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    sources_send_ended ended;
    memset(&spec, 0, sizeof spec);
    spec.status = 200U;
    spec.driver_outcome = TELEGRAM_SEND_DRIVER_ANSWERED;
    spec.in_blob = 1U;
    spec.exchanged = 1U;
    memset(spec.blob_hash, 0x5AU, sizeof spec.blob_hash);
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    CHECK(test, (result.outcome == 4U) & (result.http_status == 200U) & (result.exchanged == 1U));
    CHECK(test, telegram_send_audit_finish_result(&item, &result, &ended));
    CHECK(test, (ended.outcome == 3U) & (ended.reason == 4U) & (ended.http_status == 200U));
}
static void t_tg_send_audit_answered_zero_length_blob_falls_back(ctest_t *test) {
    static const char empty_body[] = "";
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    uint8_t hash[SOURCES_HASH_BYTES];
    memset(&spec, 0, sizeof spec);
    CHECK(test, sha256_of(empty_body, 0U, hash));
    telegram_send_bench_set_blob((const unsigned char *)empty_body, 0U, hash);
    spec.status = 200U;
    spec.driver_outcome = TELEGRAM_SEND_DRIVER_ANSWERED;
    spec.in_blob = 1U;
    spec.exchanged = 1U;
    memcpy(spec.blob_hash, hash, sizeof hash);
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    CHECK(test, (result.outcome == 4U) & (result.http_status == 200U) & (result.exchanged == 1U));
}
static void t_tg_send_audit_answered_body_bytes_beyond_tail_rejected(ctest_t *test) {
    telegram_send_audit_answered_layout_case(test, 10U, 0U);
}
static void t_tg_send_audit_answered_plain_sum_beyond_tail_rejected(ctest_t *test) {
    telegram_send_audit_answered_layout_case(test, 0U, 10U);
}
static void t_tg_send_audit_answered_status_above_599_clamps(ctest_t *test) {
    telegram_send_item item;
    outcall_answered_blobs head;
    outcall_result result;
    CHECK(test, telegram_send_audit_start_default(&item));
    memset(&head, 0, sizeof head);
    head.go_seq = item.go_seq;
    head.status = 600U;
    head.outcome = TELEGRAM_SEND_DRIVER_ANSWERED;
    head.exchanged = 1U;
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_audit_step_answered(&head, NULL, 0U, true));
    CHECK(test, telegram_send_audit_last_result(&result));
    CHECK(test, (result.outcome == 4U) & (result.http_status == 0U) & (result.exchanged == 1U));
    CHECK(test, (telegram_send_audit_output_count() == 1U) & telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_answered_before_go_ignored(ctest_t *test) {
    sources_send_wanted wanted;
    telegram_send_answer_spec spec;
    CHECK(test, telegram_send_bench_open());
    telegram_send_bench_make_wanted(0x51U, 5U, 10U, &wanted);
    CHECK(test, telegram_send_bench_send_wanted(&wanted));
    telegram_send_audit_inline_spec(&spec, 200U, "{\"ok\":true,\"result\":{\"message_id\":1}}", 0U);
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_bench_answer(&spec, 1U));
    CHECK(test, (telegram_send_audit_output_count() == 0U) & telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_answered_go_seq_zero_ignored(ctest_t *test) {
    telegram_send_answer_spec spec;
    CHECK(test, telegram_send_audit_start_default(&(telegram_send_item){0}));
    telegram_send_audit_inline_spec(&spec, 200U, "{\"ok\":true,\"result\":{\"message_id\":1}}", 0U);
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_bench_answer(&spec, 0U));
    CHECK(test, (telegram_send_audit_output_count() == 0U) & telegram_send_audit_state_unchanged());
}
static void t_tg_send_audit_answered_stale_go_seq_ignored(ctest_t *test) {
    telegram_send_item item;
    telegram_send_answer_spec spec;
    CHECK(test, telegram_send_audit_start_default(&item));
    telegram_send_audit_inline_spec(&spec, 200U, "{\"ok\":true,\"result\":{\"message_id\":1}}", 0U);
    telegram_send_audit_mark_state();
    CHECK(test, telegram_send_bench_answer(&spec, item.go_seq + 1U));
    CHECK(test, (telegram_send_audit_output_count() == 0U) & telegram_send_audit_state_unchanged());
}

CTEST_SUITE("telegram_send_audit_body",
            {"answered_missing_blob_falls_back", t_tg_send_audit_answered_missing_blob_falls_back},
            {"answered_zero_length_blob_falls_back", t_tg_send_audit_answered_zero_length_blob_falls_back},
            {"answered_body_bytes_beyond_tail_rejected", t_tg_send_audit_answered_body_bytes_beyond_tail_rejected},
            {"answered_plain_sum_beyond_tail_rejected", t_tg_send_audit_answered_plain_sum_beyond_tail_rejected},
            {"answered_status_above_599_clamps", t_tg_send_audit_answered_status_above_599_clamps},
            {"answered_before_go_ignored", t_tg_send_audit_answered_before_go_ignored},
            {"answered_go_seq_zero_ignored", t_tg_send_audit_answered_go_seq_zero_ignored},
            {"answered_stale_go_seq_ignored", t_tg_send_audit_answered_stale_go_seq_ignored}
)
