#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify_client/tests/verify_client_bench.h"
#include "systems/desk/work/verify_client/verify_client.h"

static verify_client_bench answer_bench;
static uint8_t answer_frame_hash[WORK_HASH_BYTES];
static uint8_t answer_field_hash[WORK_HASH_BYTES];
static char answer_field_text[] = "Show 1";
static unsigned char answer_frame_data[] = {0x89u, 0x50u, 0x4Eu, 0x47u, 0x01u, 0x02u, 0x03u};

static bool verify_client_answer_setup(void) {
    if (!verify_client_bench_open(&answer_bench, verify_client_bench_scripted_codec())) return false;
    verify_client_bench_add_blob(&answer_bench, answer_frame_data, sizeof answer_frame_data, answer_frame_hash);
    verify_client_bench_add_blob(&answer_bench, answer_field_text, (uint32_t)strlen(answer_field_text), answer_field_hash);
    return true;
}

static bool verify_client_answer_ask(uint32_t run_id, uint16_t step_index, uint8_t question_code) {
    verify_client_bench_ask_spec spec = {.run_id = run_id, .step_index = step_index,
                                         .question_code = question_code, .field_code = WORK_FIELD_NONE};
    memcpy(spec.frame_hash, answer_frame_hash, WORK_HASH_BYTES);
    return verify_client_bench_ask(&answer_bench, &spec);
}

static bool verify_client_answer_preview(uint32_t run_id, uint16_t step_index, uint8_t field_code) {
    verify_client_bench_ask_spec spec = {.run_id = run_id, .step_index = step_index,
                                         .question_code = WORK_QID_PREVIEW_MATCHES, .field_code = field_code,
                                         .preview = 1u};
    memcpy(spec.frame_hash, answer_frame_hash, WORK_HASH_BYTES);
    memcpy(spec.field_hash, answer_field_hash, WORK_HASH_BYTES);
    return verify_client_bench_preview(&answer_bench, &spec);
}

static bool verify_client_answer_send(uint64_t go_seq, const char *body, bool in_blob) {
    verify_client_bench_answer_spec spec = {.go_seq = go_seq, .body = body,
                                            .body_len = (uint32_t)strlen(body), .status = 200u,
                                            .outcome = 0u, .exchanged = 1u, .in_blob = in_blob ? 1u : 0u};
    return verify_client_bench_answered(&answer_bench, &spec);
}

static bool verify_client_answer_drive_step(uint64_t *out_go_seq) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request_blobs fixed;
    if (!verify_client_answer_ask(1u, 1u, WORK_QID_SCREEN_MATCHES)) return false;
    if (!verify_client_bench_tick(&answer_bench, 0u)) return false;
    if (!verify_client_bench_find_last(&answer_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload)) return false;
    memcpy(&fixed, payload, sizeof fixed);
    *out_go_seq = fixed.go_seq;
    return true;
}

static const work_verify_replied *verify_client_answer_replied(ctest_t *test) {
    static work_verify_replied answer_replied;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, verify_client_bench_find_last(&answer_bench, WORK_VERIFY_REPLIED, &head, &payload));
    if (payload == NULL) return NULL;
    memcpy(&answer_replied, payload, sizeof answer_replied);
    return &answer_replied;
}

static const work_verify_usage *verify_client_answer_usage(ctest_t *test) {
    static work_verify_usage answer_usage;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, verify_client_bench_find_last(&answer_bench, WORK_VERIFY_USAGE, &head, &payload));
    if (payload == NULL) return NULL;
    memcpy(&answer_usage, payload, sizeof answer_usage);
    return &answer_usage;
}

static void t_verify_client_refused_answer_emits_refused_and_usage(ctest_t *test) {
    const char *body = "in=7 out=0 refused=1\nnot json text";
    uint64_t go_seq = 0u;
    const work_verify_replied *replied;
    const work_verify_usage *usage;
    CHECK(test, verify_client_answer_setup());
    CHECK(test, verify_client_answer_drive_step(&go_seq));
    CHECK(test, verify_client_answer_send(go_seq, body, false));
    replied = verify_client_answer_replied(test);
    usage = verify_client_answer_usage(test);
    CHECK_EQ_U64(test, replied->answer_code, WORK_VERIFY_REFUSED);
    CHECK_EQ_U64(test, replied->question_kind, WORK_QKIND_STEP);
    CHECK_EQ_U64(test, usage->tokens_in, 7);
    CHECK_EQ_U64(test, usage->tokens_out, 0);
    CHECK_EQ_U64(test, usage->answer_code, WORK_VERIFY_REFUSED);
    CHECK(test, !verify_client_bench_outputs_contain(&answer_bench, "not json text", 13u));
}

static void t_verify_client_bad_reply_emits_bad_reply_and_usage(ctest_t *test) {
    const char *body = "in=3 out=4 refused=0\nnot json";
    uint64_t go_seq = 0u;
    const work_verify_replied *replied;
    const work_verify_usage *usage;
    CHECK(test, verify_client_answer_setup());
    CHECK(test, verify_client_answer_drive_step(&go_seq));
    CHECK(test, verify_client_answer_send(go_seq, body, false));
    replied = verify_client_answer_replied(test);
    usage = verify_client_answer_usage(test);
    CHECK_EQ_U64(test, replied->answer_code, WORK_VERIFY_BAD_REPLY);
    CHECK_EQ_U64(test, usage->tokens_in, 3);
    CHECK_EQ_U64(test, usage->tokens_out, 4);
    CHECK_EQ_U64(test, usage->answer_code, WORK_VERIFY_BAD_REPLY);
    CHECK(test, !verify_client_bench_outputs_contain(&answer_bench, "not json", 8u));
}

static void t_verify_client_reply_with_extra_text_is_bad_reply(ctest_t *test) {
    const char *body = "in=1 out=1 refused=0\n{\"answer\":\"yes\"} true";
    uint64_t go_seq = 0u;
    const work_verify_replied *replied;
    CHECK(test, verify_client_answer_setup());
    CHECK(test, verify_client_answer_drive_step(&go_seq));
    CHECK(test, verify_client_answer_send(go_seq, body, false));
    replied = verify_client_answer_replied(test);
    CHECK_EQ_U64(test, replied->answer_code, WORK_VERIFY_BAD_REPLY);
    CHECK(test, !verify_client_bench_outputs_contain(&answer_bench, "true", 4u));
}

static void t_verify_client_malformed_envelope_is_bad_reply(ctest_t *test) {
    const char *body = "garbage";
    uint64_t go_seq = 0u;
    const work_verify_usage *usage;
    CHECK(test, verify_client_answer_setup());
    CHECK(test, verify_client_answer_drive_step(&go_seq));
    CHECK(test, verify_client_answer_send(go_seq, body, false));
    CHECK_EQ_U64(test, verify_client_answer_replied(test)->answer_code, WORK_VERIFY_BAD_REPLY);
    usage = verify_client_answer_usage(test);
    CHECK_EQ_U64(test, usage->tokens_in, 0);
    CHECK_EQ_U64(test, usage->tokens_out, 0);
}

static void verify_client_answer_two_questions_first(ctest_t *test, outcall_request_blobs *first_fixed) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, verify_client_answer_ask(1u, 1u, WORK_QID_SCREEN_MATCHES));
    CHECK(test, verify_client_answer_preview(2u, 2u, WORK_FIELD_TITLE));
    CHECK(test, verify_client_bench_tick(&answer_bench, 0u));
    CHECK(test, verify_client_bench_find_last(&answer_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload));
    memcpy(first_fixed, payload, sizeof *first_fixed);
    CHECK_EQ_U64(test, first_fixed->blob_count, 1);
    CHECK_EQ_U64(test, verify_client_bench_state(&answer_bench)->items[1].call, 2);
    CHECK(test, verify_client_bench_tick(&answer_bench, 0u));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&answer_bench, WORK_OUTCALL_REQUEST_BLOBS), 0);
}

static void verify_client_answer_two_questions_second(ctest_t *test, const outcall_request_blobs *first_fixed) {
    const char *first_body = "in=2 out=1 refused=0\n{\"answer\":\"yes\"}";
    const char *second_body = "in=5 out=2 refused=0\n{\"answer\":\"no\"}";
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request_blobs second_fixed;
    CHECK(test, verify_client_answer_send(first_fixed->go_seq, first_body, false));
    CHECK(test, verify_client_bench_tick(&answer_bench, 0u));
    CHECK(test, verify_client_bench_find_last(&answer_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload));
    memcpy(&second_fixed, payload, sizeof second_fixed);
    CHECK_EQ_U64(test, second_fixed.blob_count, 2);
    CHECK(test, verify_client_answer_send(second_fixed.go_seq, second_body, false));
    CHECK_EQ_U64(test, verify_client_answer_replied(test)->answer_code, WORK_VERIFY_NO);
    CHECK_EQ_U64(test, verify_client_answer_usage(test)->tokens_in, 5);
}

static void t_verify_client_two_questions_keep_one_call_in_flight(ctest_t *test) {
    outcall_request_blobs first_fixed;
    CHECK(test, verify_client_answer_setup());
    verify_client_answer_two_questions_first(test, &first_fixed);
    verify_client_answer_two_questions_second(test, &first_fixed);
}

static void t_verify_client_restart_in_flight_emits_nothing(ctest_t *test) {
    const char *body = "in=2 out=1 refused=0\n{\"answer\":\"yes\"}";
    uint64_t go_seq = 0u;
    CHECK(test, verify_client_answer_setup());
    CHECK(test, verify_client_answer_drive_step(&go_seq));
    CHECK(test, verify_client_bench_restart(&answer_bench, 2u));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&answer_bench, WORK_VERIFY_REPLIED), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&answer_bench, WORK_VERIFY_USAGE), 0);
    CHECK_EQ_U64(test, verify_client_bench_state(&answer_bench)->items[0].used, 0);
    CHECK(test, verify_client_answer_send(go_seq, body, false));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&answer_bench, WORK_VERIFY_REPLIED), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&answer_bench, WORK_VERIFY_USAGE), 0);
}

static void t_verify_client_answer_after_timeout_emits_nothing(ctest_t *test) {
    const char *body = "in=2 out=1 refused=0\n{\"answer\":\"yes\"}";
    uint64_t go_seq = 0u;
    CHECK(test, verify_client_answer_setup());
    CHECK(test, verify_client_bench_timeout_set(&answer_bench, 2u));
    CHECK(test, verify_client_answer_drive_step(&go_seq));
    CHECK(test, verify_client_bench_tick(&answer_bench, 0u));
    CHECK_EQ_U64(test, verify_client_bench_state(&answer_bench)->items[0].expired, 1);
    CHECK(test, verify_client_answer_send(go_seq, body, false));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&answer_bench, WORK_VERIFY_REPLIED), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&answer_bench, WORK_VERIFY_USAGE), 0);
}

static void t_verify_client_transport_failure_emits_no_answer(ctest_t *test) {
    uint64_t go_seq = 0u;
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    CHECK(test, verify_client_answer_setup());
    CHECK(test, verify_client_answer_drive_step(&go_seq));
    verify_client_bench_answer_spec spec = {.go_seq = go_seq, .status = 0u, .outcome = 1u,
                                            .exchanged = 0u, .in_blob = 0u};
    CHECK(test, verify_client_bench_answered(&answer_bench, &spec));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&answer_bench, WORK_VERIFY_REPLIED), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&answer_bench, WORK_VERIFY_USAGE), 0);
    CHECK(test, verify_client_bench_find_last(&answer_bench, WORK_OUTCALL_RESULT, &head, &payload));
    if (payload == NULL) return;
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, result.exchanged, 0);
}

static void t_verify_client_answer_in_blob_parses_reply(ctest_t *test) {
    const char *body = "in=9 out=6 refused=0\n{\"answer\":\"no\"}";
    uint64_t go_seq = 0u;
    const work_verify_replied *replied;
    CHECK(test, verify_client_answer_setup());
    CHECK(test, verify_client_answer_drive_step(&go_seq));
    CHECK(test, verify_client_answer_send(go_seq, body, true));
    replied = verify_client_answer_replied(test);
    CHECK_EQ_U64(test, replied->answer_code, WORK_VERIFY_NO);
    CHECK_EQ_U64(test, verify_client_answer_usage(test)->tokens_in, 9);
    CHECK_EQ_U64(test, verify_client_answer_usage(test)->tokens_out, 6);
}

CTEST_SUITE("verify_client_answer",
            {"verify_client_refused_answer_emits_refused_and_usage",
             t_verify_client_refused_answer_emits_refused_and_usage},
            {"verify_client_bad_reply_emits_bad_reply_and_usage",
             t_verify_client_bad_reply_emits_bad_reply_and_usage},
            {"verify_client_reply_with_extra_text_is_bad_reply",
             t_verify_client_reply_with_extra_text_is_bad_reply},
            {"verify_client_malformed_envelope_is_bad_reply", t_verify_client_malformed_envelope_is_bad_reply},
            {"verify_client_two_questions_keep_one_call_in_flight",
             t_verify_client_two_questions_keep_one_call_in_flight},
            {"verify_client_restart_in_flight_emits_nothing", t_verify_client_restart_in_flight_emits_nothing},
            {"verify_client_answer_after_timeout_emits_nothing",
             t_verify_client_answer_after_timeout_emits_nothing},
            {"verify_client_transport_failure_emits_no_answer",
             t_verify_client_transport_failure_emits_no_answer},
            {"verify_client_answer_in_blob_parses_reply", t_verify_client_answer_in_blob_parses_reply})
