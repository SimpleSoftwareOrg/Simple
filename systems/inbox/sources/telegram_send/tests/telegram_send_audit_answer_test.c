#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_audit_support.h"



static void telegram_send_audit_200_refused_case(ctest_t *test, const char *json) {
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    telegram_send_done_arg done_arg;
    sources_send_ended ended;
    telegram_send_audit_inline_spec(&spec, 200U, json, 0U);
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK(test, (result.outcome == 4U) & (result.http_status == 200U) & (result.exchanged == 1U) &
               (done_arg.has_far_id == 0U) & (done_arg.fail_reason == 0U));
    CHECK(test, telegram_send_audit_finish_result(&item, &result, &ended));
    CHECK(test, (ended.outcome == 3U) & (ended.reason == 4U) & (ended.http_status == 200U) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 0U));
}

static void telegram_send_audit_ok_message_case(ctest_t *test, const char *json, const char *preimage) {
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    sources_send_ended ended;
    uint8_t expect_hash[SOURCES_HASH_BYTES];
    CHECK(test, sha256_of(preimage, strlen(preimage), expect_hash));
    telegram_send_audit_inline_spec(&spec, 200U, json, 0U);
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    CHECK(test, (result.outcome == 0U) & (result.http_status == 200U) & (result.exchanged == 1U));
    CHECK(test, telegram_send_audit_finish_result(&item, &result, &ended));
    CHECK(test, (ended.outcome == 1U) & (ended.reason == 0U) & (ended.http_status == 200U) &
               (memcmp(ended.far_id_hash, expect_hash, SOURCES_HASH_BYTES) == 0) &
               (telegram_send_pending_count(telegram_send_bench_book()) == 0U));
}

static bool telegram_send_audit_privacy_step(ctest_t *test, uint16_t status, bool in_blob) {
    const char phrase[] = "far-secret-description-phrase";
    const char json[] = "{\"ok\":false,\"description\":\"far-secret-description-phrase\"}";
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    sources_send_ended ended;
    uint8_t hash[SOURCES_HASH_BYTES];
    telegram_send_audit_inline_spec(&spec, status, json, 0U);
    if (in_blob) {
        spec.in_blob = 1U;
        spec.body = NULL;
        spec.body_len = (uint32_t)strlen(json);
        if (!sha256_of(json, spec.body_len, hash)) return false;
        telegram_send_bench_set_blob((const unsigned char *)json, spec.body_len, hash);
        memcpy(spec.blob_hash, hash, sizeof hash);
    }
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    if (!telegram_send_bench_all_outputs_lack(phrase)) return false;
    if (!telegram_send_audit_finish_result(&item, &result, &ended)) return false;
    return telegram_send_bench_all_outputs_lack(phrase);
}

static void telegram_send_audit_privacy_case(ctest_t *test, uint16_t status, bool in_blob) {
    CHECK(test, telegram_send_audit_privacy_step(test, status, in_blob));
}

static void t_tg_send_audit_200_message_id_0_bad_answer(ctest_t *test) {
    telegram_send_audit_200_refused_case(test, "{\"ok\":true,\"result\":{\"message_id\":0}}");
}
static void t_tg_send_audit_200_message_id_1_sent(ctest_t *test) {
    telegram_send_audit_ok_message_case(test, "{\"ok\":true,\"result\":{\"message_id\":1}}", "tg:sent:1");
}
static void t_tg_send_audit_200_message_id_largest_sent(ctest_t *test) {
    telegram_send_audit_ok_message_case(test, "{\"ok\":true,\"result\":{\"message_id\":9223372036854775807}}",
                                        "tg:sent:9223372036854775807");
}
static void t_tg_send_audit_200_message_id_negative_bad_answer(ctest_t *test) {
    telegram_send_audit_200_refused_case(test, "{\"ok\":true,\"result\":{\"message_id\":-1}}");
}
static void t_tg_send_audit_200_message_id_string_bad_answer(ctest_t *test) {
    telegram_send_audit_200_refused_case(test, "{\"ok\":true,\"result\":{\"message_id\":\"1\"}}");
}
static void t_tg_send_audit_200_message_id_missing_bad_answer(ctest_t *test) {
    telegram_send_audit_200_refused_case(test, "{\"ok\":true,\"result\":{}}");
}
static void t_tg_send_audit_200_ok_false_bad_answer(ctest_t *test) {
    telegram_send_audit_200_refused_case(test, "{\"ok\":false,\"description\":\"far-secret-text\"}");
}
static void t_tg_send_audit_200_ok_false_error_code_400_refused(ctest_t *test) {
    telegram_send_answer_spec spec;
    telegram_send_item item;
    outcall_result result;
    sources_send_ended ended;
    telegram_send_audit_inline_spec(&spec, 200U,
                                    "{\"ok\":false,\"error_code\":400,\"description\":\"far-secret-text\"}", 0U);
    CHECK(test, telegram_send_audit_answer_default(&spec, &item, &result));
    CHECK(test, telegram_send_bench_all_outputs_lack("far-secret-text"));
    CHECK(test, (result.outcome == 1U) & (result.http_status == 200U) & (result.exchanged == 1U));
    CHECK(test, telegram_send_audit_finish_result(&item, &result, &ended));
    CHECK(test, (ended.outcome == 2U) & (ended.reason == 1U) & (ended.http_status == 200U));
}
static void t_tg_send_audit_description_never_in_events_inline(ctest_t *test) {
    static const uint16_t statuses[] = {200U, 400U, 401U, 413U, 422U, 429U, 500U};
    for (uint32_t index = 0U; index < sizeof statuses / sizeof statuses[0]; index++) {
        telegram_send_audit_privacy_case(test, statuses[index], false);
    }
}
static void t_tg_send_audit_description_never_in_events_blob(ctest_t *test) {
    static const uint16_t statuses[] = {200U, 400U, 401U, 413U, 422U, 429U, 500U};
    for (uint32_t index = 0U; index < sizeof statuses / sizeof statuses[0]; index++) {
        telegram_send_audit_privacy_case(test, statuses[index], true);
    }
}

static void t_tg_send_audit_json_ok_true_without_result(ctest_t *test) {
    telegram_send_audit_200_refused_case(test, "{\"ok\":true}");
}
static void t_tg_send_audit_json_ok_true_result_scalar(ctest_t *test) {
    telegram_send_audit_200_refused_case(test, "{\"ok\":true,\"result\":true}");
}
static void t_tg_send_audit_json_ok_true_result_array(ctest_t *test) {
    telegram_send_audit_200_refused_case(test, "{\"ok\":true,\"result\":[1]}");
}

CTEST_SUITE("telegram_send_audit_answer",
            {"200_message_id_0_bad_answer", t_tg_send_audit_200_message_id_0_bad_answer},
            {"200_message_id_1_sent", t_tg_send_audit_200_message_id_1_sent},
            {"200_message_id_largest_sent", t_tg_send_audit_200_message_id_largest_sent},
            {"200_message_id_negative_bad_answer", t_tg_send_audit_200_message_id_negative_bad_answer},
            {"200_message_id_string_bad_answer", t_tg_send_audit_200_message_id_string_bad_answer},
            {"200_message_id_missing_bad_answer", t_tg_send_audit_200_message_id_missing_bad_answer},
            {"200_ok_false_bad_answer", t_tg_send_audit_200_ok_false_bad_answer},
            {"200_ok_false_error_code_400_refused", t_tg_send_audit_200_ok_false_error_code_400_refused},
            {"description_never_in_events_inline", t_tg_send_audit_description_never_in_events_inline},
            {"description_never_in_events_blob", t_tg_send_audit_description_never_in_events_blob},
            {"json_ok_true_without_result", t_tg_send_audit_json_ok_true_without_result},
            {"json_ok_true_result_scalar", t_tg_send_audit_json_ok_true_result_scalar},
            {"json_ok_true_result_array", t_tg_send_audit_json_ok_true_result_array}
)
