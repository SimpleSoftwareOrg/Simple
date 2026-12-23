#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/work/content_bind/content_bind.h"

void content_bind_audit_open_text(ctest_t *test, const char *job_text, uint32_t job_len);
void content_bind_audit_default_reply(void);
void content_bind_audit_reply_envelope(const void *envelope, size_t envelope_len);
void content_bind_audit_step_reply(ctest_t *test);
void content_bind_audit_load_result(ctest_t *test);
void content_bind_audit_done(ctest_t *test);
void content_bind_audit_check_fail_detail(ctest_t *test, uint8_t expected_code, uint8_t expected_slot);
void content_bind_audit_check_idle(ctest_t *test);
void content_bind_audit_expect_fail(ctest_t *test, uint8_t expected_code, uint8_t expected_slot);
void content_bind_audit_run_envelope(ctest_t *test, const char *envelope, uint8_t expected_code);
void content_bind_audit_run_outcome(ctest_t *test, uint8_t outcome, uint16_t status, uint8_t expected_code);
void content_bind_audit_put_blob(uint32_t slot, const void *bytes, size_t bytes_len);
uint8_t *content_bind_audit_blob_hash(uint32_t slot);
const content_bind_state *content_bind_audit_state(void);
evtest_kit *content_bind_audit_kit(void);
outcall_answered_headers *content_bind_audit_reply(void);
const outcall_result *content_bind_audit_result(void);
const cbind_done_arg *content_bind_audit_done_arg(void);
void content_bind_audit_snapshot(void);
void content_bind_audit_state_same(ctest_t *test);
bool content_bind_audit_find_kind(uint16_t kind, ev_head *out_head, const unsigned char **out_payload);
void content_bind_audit_expect_count(ctest_t *test, uint16_t kind, uint64_t expected);

static void t_content_bind_audit_state_unknown_refusal_code(ctest_t *test) {
    content_bind_audit_run_envelope(test,
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\","
        "\"text\":\"mystery_code\"}],\"isError\":true}}",
        WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_state_empty_refusal_code(ctest_t *test) {
    content_bind_audit_run_envelope(test,
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\","
        "\"text\":\"\"}],\"isError\":true}}",
        WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_state_non_code_refusal_text(ctest_t *test) {
    content_bind_audit_run_envelope(test,
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\","
        "\"text\":\"please retry\"}],\"isError\":true}}",
        WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_state_driver_failure_outcomes(ctest_t *test) {
    for (uint8_t outcome = OUTCALL_OUTCOME_REFUSED; outcome <= OUTCALL_OUTCOME_LOST; outcome++) {
        uint8_t expected = outcome == OUTCALL_OUTCOME_TOO_LARGE ? WORK_FAIL_BLOB_TOO_LARGE : WORK_FAIL_BLOB_FETCH;
        content_bind_audit_run_outcome(test, outcome, 200u, expected);
    }
}

static void t_content_bind_audit_state_http_404_blob_fetch(ctest_t *test) {
    content_bind_audit_run_outcome(test, OUTCALL_OUTCOME_OK, 404u, WORK_FAIL_BLOB_FETCH);
}

static void t_content_bind_audit_state_http_413_too_large(ctest_t *test) {
    content_bind_audit_run_outcome(test, OUTCALL_OUTCOME_OK, 413u, WORK_FAIL_BLOB_TOO_LARGE);
}

static void t_content_bind_audit_state_missing_reply_blob(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_default_reply();
    memset(content_bind_audit_reply()->blob_hash, 0x22, 32u);
    content_bind_audit_expect_fail(test, WORK_FAIL_BLOB_MISSING, 0u);
}

static void t_content_bind_audit_state_stale_go_seq_ignored(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_default_reply();
    content_bind_audit_reply()->go_seq += 1u;
    content_bind_audit_snapshot();
    content_bind_audit_step_reply(test);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_state_stale_done_call_ignored(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    outcall_done done = {.service = 2u, .operation = 1u, .call = 2u, .outcome = OUTCALL_OUTCOME_OK, .http_status = 200u};
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_snapshot();
    CHECK_EQ_I64(test, evtest_kit_step(content_bind_audit_kit(),
        &(evtest_event){WORK_OUTCALL_DONE, sizeof done, &done, 4000000, true}), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_state_wrong_service_done_ignored(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    outcall_done done = {.service = 3u, .operation = 1u, .call = 1u, .outcome = OUTCALL_OUTCOME_OK, .http_status = 200u};
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_snapshot();
    CHECK_EQ_I64(test, evtest_kit_step(content_bind_audit_kit(),
        &(evtest_event){WORK_OUTCALL_DONE, sizeof done, &done, 4000000, true}), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_state_done_driver_failure_fallback(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    outcall_done done = {.service = 2u, .operation = 1u, .call = 1u,
                         .outcome = OUTCALL_OUTCOME_TIMEOUT, .http_status = 200u};
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    CHECK_EQ_I64(test, evtest_kit_step(content_bind_audit_kit(),
        &(evtest_event){WORK_OUTCALL_DONE, sizeof done, &done, 4000000, true}), EVTEST_OK);
    content_bind_audit_expect_count(test, WORK_CLUB_FAIL_DETAIL, 1u);
    content_bind_audit_expect_count(test, WORK_CONTENT_FAILED, 1u);
    content_bind_audit_check_fail_detail(test, WORK_FAIL_BLOB_FETCH, 0u);
    content_bind_audit_check_idle(test);
}

static void t_content_bind_audit_state_untypeable_answer_count(ctest_t *test) {
    static const char bad_text[] = "{\"title\":\"Caf\xE2\x80\xAE\"}";
    static const char envelope[] =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\","
        "\"text\":\"{\\\"title\\\":\\\"Caf\xE2\x80\xAE\\\"}\"}],\"isError\":false}}";
    const unsigned char *ptr = NULL;
    ev_head head;
    work_club_fail_detail detail;
    content_bind_audit_open_text(test, bad_text, (uint32_t)(sizeof bad_text - 1u));
    content_bind_audit_reply_envelope(envelope, sizeof envelope - 1u);
    content_bind_audit_expect_fail(test, WORK_FAIL_TEXT_NOT_TYPEABLE, 0u);
    CHECK(test, content_bind_audit_find_kind(WORK_CLUB_FAIL_DETAIL, &head, &ptr));
    if (ptr == NULL) return;
    memcpy(&detail, ptr, sizeof detail);
    CHECK_EQ_U64(test, detail.untypeable_count, 1u);
}

static void t_content_bind_audit_state_stale_answer_after_failure_ignored(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_reply_envelope("not json", 8u);
    content_bind_audit_expect_fail(test, WORK_FAIL_BLOB_FETCH, 0u);
    content_bind_audit_default_reply();
    content_bind_audit_put_blob(0u, "{}", 2u);
    memcpy(content_bind_audit_reply()->blob_hash, content_bind_audit_blob_hash(0u), 32u);
    content_bind_audit_snapshot();
    content_bind_audit_step_reply(test);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_state_reply_blob_hash_mismatch_refused(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    static const char envelope[] =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\","
        "\"text\":\"{\\\"title\\\":\\\"Ok\\\"}\"}],\"isError\":false}}";
    uint8_t correct_hash[32];
    uint8_t wrong_key[32];
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_default_reply();
    content_bind_audit_put_blob(0u, envelope, sizeof envelope - 1u);
    memcpy(correct_hash, content_bind_audit_blob_hash(0u), 32u);
    CHECK(test, sha256_of("different reply blob", 20u, wrong_key));
    CHECK(test, memcmp(correct_hash, wrong_key, 32u) != 0);
    memcpy(content_bind_audit_blob_hash(0u), wrong_key, 32u);
    memcpy(content_bind_audit_reply()->blob_hash, wrong_key, 32u);
    content_bind_audit_expect_fail(test, WORK_FAIL_BLOB_HASH_MISMATCH, 0u);
    CHECK_EQ_U64(test, content_bind_audit_state()->stored_text_valid, 0u);
    CHECK(test, content_bind_audit_state()->stored_text_envelope[0] == 0u);
}

static void t_content_bind_audit_state_late_done_after_run_ignored(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    static const char envelope[] =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\","
        "\"text\":\"{\\\"title\\\":\\\"Ok\\\"}\"}],\"isError\":false}}";
    outcall_done done = {.service = 2u, .operation = 1u, .call = 1u, .outcome = OUTCALL_OUTCOME_OK, .http_status = 200u};
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_reply_envelope(envelope, sizeof envelope - 1u);
    content_bind_audit_step_reply(test);
    content_bind_audit_load_result(test);
    content_bind_audit_done(test);
    content_bind_audit_expect_count(test, WORK_RUN_WANTED, 1u);
    memcpy(done.done_arg, content_bind_audit_done_arg(), sizeof done.done_arg);
    content_bind_audit_snapshot();
    CHECK_EQ_I64(test, evtest_kit_step(content_bind_audit_kit(),
        &(evtest_event){WORK_OUTCALL_DONE, sizeof done, &done, 5000000, true}), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_state_failed_answer_clears_envelope_hash(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    static const uint8_t zero_hash[32] = {0};
    uint8_t failed_hash[32];
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_default_reply();
    content_bind_audit_put_blob(0u, "not json", 8u);
    memcpy(failed_hash, content_bind_audit_blob_hash(0u), 32u);
    memcpy(content_bind_audit_reply()->blob_hash, failed_hash, 32u);
    content_bind_audit_expect_fail(test, WORK_FAIL_BLOB_FETCH, 0u);
    CHECK_EQ_U64(test, content_bind_audit_state()->stored_text_valid, 0u);
    CHECK_EQ_MEM(test, content_bind_audit_state()->stored_text_envelope, 32u, zero_hash, 32u);
    CHECK_EQ_MEM(test, content_bind_audit_state()->stored_text_hash, 32u, zero_hash, 32u);
}

CTEST_SUITE("content_bind_audit_state",
    {"content_bind_audit_state_unknown_refusal_code", t_content_bind_audit_state_unknown_refusal_code},
    {"content_bind_audit_state_empty_refusal_code", t_content_bind_audit_state_empty_refusal_code},
    {"content_bind_audit_state_non_code_refusal_text", t_content_bind_audit_state_non_code_refusal_text},
    {"content_bind_audit_state_driver_failure_outcomes", t_content_bind_audit_state_driver_failure_outcomes},
    {"content_bind_audit_state_http_404_blob_fetch", t_content_bind_audit_state_http_404_blob_fetch},
    {"content_bind_audit_state_http_413_too_large", t_content_bind_audit_state_http_413_too_large},
    {"content_bind_audit_state_missing_reply_blob", t_content_bind_audit_state_missing_reply_blob},
    {"content_bind_audit_state_stale_go_seq_ignored", t_content_bind_audit_state_stale_go_seq_ignored},
    {"content_bind_audit_state_stale_done_call_ignored", t_content_bind_audit_state_stale_done_call_ignored},
    {"content_bind_audit_state_wrong_service_done_ignored", t_content_bind_audit_state_wrong_service_done_ignored},
    {"content_bind_audit_state_done_driver_failure_fallback", t_content_bind_audit_state_done_driver_failure_fallback},
    {"content_bind_audit_state_untypeable_answer_count", t_content_bind_audit_state_untypeable_answer_count},
    {"content_bind_audit_state_reply_blob_hash_mismatch_refused", t_content_bind_audit_state_reply_blob_hash_mismatch_refused},
    {"content_bind_audit_state_late_done_after_run_ignored", t_content_bind_audit_state_late_done_after_run_ignored},
    {"content_bind_audit_state_failed_answer_clears_envelope_hash", t_content_bind_audit_state_failed_answer_clears_envelope_hash},
    {"content_bind_audit_state_stale_answer_after_failure_ignored", t_content_bind_audit_state_stale_answer_after_failure_ignored}
)
