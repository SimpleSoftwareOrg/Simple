#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "systems/desk/work/verify_client/tests/verify_client_bench.h"
#include "systems/desk/work/verify_client/verify_client.h"

static verify_client_bench control_bench;
static verify_client_state control_saved;
static uint8_t control_frame_hash[WORK_HASH_BYTES];
static uint8_t control_hash_a[WORK_HASH_BYTES];
static uint8_t control_hash_b[WORK_HASH_BYTES];
static work_control_check control_records[2];
static unsigned char control_frame_data[] = {0x89u, 0x50u, 0x4Eu, 0x47u, 0x31u, 0x32u, 0x33u};

static work_control_check verify_client_control_test_record(uint16_t step_index, uint8_t has_crop,
                                                             uint8_t fallback) {
    work_control_check record;
    memset(&record, 0, sizeof record);
    record.step_index = step_index;
    record.has_crop = has_crop;
    record.left = 200u;
    record.top = 120u;
    record.width = 400u;
    record.height = 40u;
    if (has_crop != 0u) {
        record.tol_pct = 7u;
        record.delta = 11u;
        verify_client_bench_fill(record.crop_hash, WORK_HASH_BYTES, 61u);
    }
    record.fallback_qid = fallback;
    if (fallback == WORK_QID_LOCATE_CONTROL) {
        memcpy(record.label, "Publish", 7u);
        record.label_len = 7u;
    }
    return record;
}

static bool verify_client_control_test_open(const verify_client_codec *codec) {
    verify_client_bench_fill(control_hash_a, WORK_HASH_BYTES, 17u);
    verify_client_bench_fill(control_hash_b, WORK_HASH_BYTES, 29u);
    if (!verify_client_bench_open(&control_bench, codec)) return false;
    verify_client_bench_add_blob(&control_bench, control_frame_data, sizeof control_frame_data,
                                 control_frame_hash);
    return verify_client_bench_screen_frame(&control_bench, control_frame_hash, sizeof control_frame_data);
}

static bool verify_client_control_test_step(const uint8_t hash[WORK_HASH_BYTES], uint16_t step_index,
                                            uint8_t has_crop, uint8_t fallback) {
    control_records[0] = verify_client_control_test_record(step_index, has_crop, fallback);
    return verify_client_bench_control_checks(&control_bench, hash, control_records, 1u);
}

static bool verify_client_control_test_ready(const verify_client_codec *codec, uint8_t has_crop,
                                             uint8_t fallback) {
    if (!verify_client_control_test_open(codec)) return false;
    if (!verify_client_control_test_step(control_hash_a, 2u, has_crop, fallback)) return false;
    return verify_client_bench_run_started(&control_bench, 7u, control_hash_a);
}

static bool verify_client_control_test_ask(uint32_t run_id, uint16_t step_index) {
    verify_client_bench_ask_spec spec = {.run_id = run_id, .step_index = step_index,
                                         .question_code = WORK_QID_LOCATE_CONTROL,
                                         .field_code = WORK_FIELD_NONE};
    memcpy(spec.frame_hash, control_frame_hash, WORK_HASH_BYTES);
    return verify_client_bench_ask(&control_bench, &spec);
}

static bool verify_client_control_test_last_replied(ctest_t *test, work_verify_replied *replied) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, verify_client_bench_find_last(&control_bench, WORK_VERIFY_REPLIED, &head, &payload));
    if (payload == NULL) return false;
    CHECK_EQ_U64(test, head.len, sizeof *replied);
    memcpy(replied, payload, sizeof *replied);
    return true;
}

static bool verify_client_control_test_last_wanted(ctest_t *test, framecheck_wanted *wanted) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, verify_client_bench_find_last(&control_bench, WORK_FRAMECHECK_WANTED, &head, &payload));
    if (payload == NULL) return false;
    CHECK_EQ_U64(test, head.len, sizeof *wanted);
    memcpy(wanted, payload, sizeof *wanted);
    return true;
}

static void verify_client_control_test_check_counters_local(ctest_t *test, uint32_t asked, uint32_t matched) {
    const verify_client_state *state = verify_client_bench_state(&control_bench);
    CHECK_EQ_U64(test, verify_client_local_asked(state), asked);
    CHECK_EQ_U64(test, verify_client_local_matched(state), matched);
}

static void verify_client_control_test_check_counters_model(ctest_t *test, uint32_t model, uint32_t missing) {
    const verify_client_state *state = verify_client_bench_state(&control_bench);
    CHECK_EQ_U64(test, verify_client_local_model(state), model);
    CHECK_EQ_U64(test, verify_client_local_no(state), missing);
}

static void verify_client_control_test_check_model_request(ctest_t *test, uint64_t *out_go_seq) {
    static const char question[] = "\"question\":\"locate_control\"";
    static const char label[] = "\"label\":\"Publish\"";
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request_blobs fixed;
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_OUTCALL_WANT), 1);
    CHECK(test, verify_client_bench_tick(&control_bench, 0u));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_OUTCALL_REQUEST_BLOBS), 1);
    CHECK(test, verify_client_bench_find_last(&control_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload));
    if (payload == NULL) return;
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.blob_count, 1);
    CHECK_EQ_U64(test, fixed.blob_bytes[0], sizeof control_frame_data);
    CHECK(test, verify_client_bench_outputs_contain(&control_bench, question, sizeof question - 1u));
    CHECK(test, verify_client_bench_outputs_contain(&control_bench, label, sizeof label - 1u));
    *out_go_seq = fixed.go_seq;
}

static bool verify_client_control_test_send(uint64_t go_seq, const char *body) {
    verify_client_bench_answer_spec spec = {.go_seq = go_seq, .body = body,
                                            .body_len = (uint32_t)strlen(body), .status = 200u,
                                            .outcome = 0u, .exchanged = 1u, .in_blob = 0u};
    return verify_client_bench_answered(&control_bench, &spec);
}

static void verify_client_control_test_check_point(ctest_t *test, uint16_t point_x, uint16_t point_y) {
    work_verify_replied replied;
    CHECK(test, verify_client_control_test_last_replied(test, &replied));
    CHECK_EQ_U64(test, replied.run_id, 7);
    CHECK_EQ_U64(test, replied.step_index, 2);
    CHECK_EQ_U64(test, replied.question_code, WORK_QID_LOCATE_CONTROL);
    CHECK_EQ_U64(test, replied.question_kind, WORK_QKIND_STEP);
    CHECK_EQ_U64(test, replied.answer_code, WORK_VERIFY_POINT);
    CHECK_EQ_U64(test, replied.point_x, point_x);
    CHECK_EQ_U64(test, replied.point_y, point_y);
    CHECK_EQ_MEM(test, replied.frame_hash, WORK_HASH_BYTES, control_frame_hash, WORK_HASH_BYTES);
}

static void t_verify_client_control_crop_match_gives_centre_point_without_outside_call(ctest_t *test) {
    framecheck_wanted wanted;
    CHECK(test, verify_client_control_test_ready(NULL, 1u, WORK_QID_LOCATE_CONTROL));
    CHECK(test, verify_client_control_test_ask(7u, 2u));
    CHECK_EQ_U64(test, verify_client_bench_output_count(&control_bench), 1);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_OUTCALL_WANT), 0);
    CHECK(test, verify_client_control_test_last_wanted(test, &wanted));
    CHECK_EQ_U64(test, wanted.request_num, 1);
    CHECK_EQ_U64(test, wanted.kind, FRAMECHECK_KIND_CROP);
    CHECK_EQ_U64(test, wanted.tol_pct, 7);
    CHECK_EQ_U64(test, wanted.delta, 11);
    CHECK_EQ_U64(test, wanted.left, 200);
    CHECK_EQ_U64(test, wanted.top, 120);
    CHECK_EQ_U64(test, wanted.width, 400);
    CHECK_EQ_U64(test, wanted.height, 40);
    CHECK_EQ_MEM(test, wanted.frame_hash, WORK_HASH_BYTES, control_frame_hash, WORK_HASH_BYTES);
    CHECK_EQ_MEM(test, wanted.ref_hash, WORK_HASH_BYTES, control_records[0].crop_hash, WORK_HASH_BYTES);
    CHECK(test, verify_client_bench_framecheck_done(&control_bench, 1u, FRAMECHECK_MATCH));
    verify_client_control_test_check_point(test, 400u, 140u);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_VERIFY_USAGE), 0);
    verify_client_control_test_check_counters_local(test, 1u, 1u);
    verify_client_control_test_check_counters_model(test, 0u, 0u);
}

static void t_verify_client_control_crop_miss_with_fallback_asks_model_with_label(ctest_t *test) {
    const char *body = "in=9 out=4 refused=0\n{\"answer\":\"point\",\"x\":321,\"y\":456}";
    uint64_t go_seq = 0u;
    CHECK(test, verify_client_control_test_ready(verify_client_bench_scripted_codec(), 1u,
                                                 WORK_QID_LOCATE_CONTROL));
    CHECK(test, verify_client_control_test_ask(7u, 2u));
    CHECK(test, verify_client_bench_framecheck_done(&control_bench, 1u, FRAMECHECK_NO_MATCH));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_VERIFY_REPLIED), 0);
    verify_client_control_test_check_model_request(test, &go_seq);
    CHECK(test, verify_client_control_test_send(go_seq, body));
    verify_client_control_test_check_point(test, 321u, 456u);
    verify_client_control_test_check_counters_local(test, 1u, 0u);
    verify_client_control_test_check_counters_model(test, 1u, 0u);
}

static void t_verify_client_control_crop_error_with_fallback_asks_model(ctest_t *test) {
    uint64_t go_seq = 0u;
    CHECK(test, verify_client_control_test_ready(verify_client_bench_scripted_codec(), 1u,
                                                 WORK_QID_LOCATE_CONTROL));
    CHECK(test, verify_client_control_test_ask(7u, 2u));
    CHECK(test, verify_client_bench_framecheck_done(&control_bench, 1u, FRAMECHECK_FRAME_MISSING));
    verify_client_control_test_check_model_request(test, &go_seq);
    CHECK(test, go_seq != 0u);
}

static void t_verify_client_control_model_point_outside_frame_is_bad_reply(ctest_t *test) {
    const char *body = "in=6 out=2 refused=0\n{\"answer\":\"point\",\"x\":1280,\"y\":10}";
    uint64_t go_seq = 0u;
    work_verify_replied replied;
    work_verify_usage usage;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, verify_client_control_test_ready(verify_client_bench_scripted_codec(), 0u,
                                                 WORK_QID_LOCATE_CONTROL));
    CHECK(test, verify_client_control_test_ask(7u, 2u));
    verify_client_control_test_check_model_request(test, &go_seq);
    CHECK(test, verify_client_control_test_send(go_seq, body));
    CHECK(test, verify_client_control_test_last_replied(test, &replied));
    CHECK_EQ_U64(test, replied.answer_code, WORK_VERIFY_BAD_REPLY);
    CHECK_EQ_U64(test, replied.point_x, 0);
    CHECK_EQ_U64(test, replied.point_y, 0);
    CHECK(test, verify_client_bench_find_last(&control_bench, WORK_VERIFY_USAGE, &head, &payload));
    if (payload == NULL) return;
    memcpy(&usage, payload, sizeof usage);
    CHECK_EQ_U64(test, usage.tokens_in, 6);
    CHECK_EQ_U64(test, usage.answer_code, WORK_VERIFY_BAD_REPLY);
}

static void t_verify_client_control_crop_miss_without_fallback_answers_no(ctest_t *test) {
    work_verify_replied replied;
    CHECK(test, verify_client_control_test_ready(NULL, 1u, WORK_CONTROL_FALLBACK_NONE));
    CHECK(test, verify_client_control_test_ask(7u, 2u));
    CHECK(test, verify_client_bench_framecheck_done(&control_bench, 1u, FRAMECHECK_NO_MATCH));
    CHECK(test, verify_client_control_test_last_replied(test, &replied));
    CHECK_EQ_U64(test, replied.answer_code, WORK_VERIFY_NO);
    CHECK_EQ_U64(test, replied.point_x, 0);
    CHECK_EQ_U64(test, replied.point_y, 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_VERIFY_USAGE), 0);
    verify_client_control_test_check_counters_local(test, 1u, 0u);
    verify_client_control_test_check_counters_model(test, 0u, 1u);
}

static void t_verify_client_control_fallback_only_goes_straight_to_model(ctest_t *test) {
    const char *body = "in=4 out=3 refused=0\n{\"answer\":\"point\",\"x\":12,\"y\":700}";
    uint64_t go_seq = 0u;
    CHECK(test, verify_client_control_test_ready(verify_client_bench_scripted_codec(), 0u,
                                                 WORK_QID_LOCATE_CONTROL));
    CHECK(test, verify_client_control_test_ask(7u, 2u));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_FRAMECHECK_WANTED), 0);
    verify_client_control_test_check_model_request(test, &go_seq);
    CHECK(test, verify_client_control_test_send(go_seq, body));
    verify_client_control_test_check_point(test, 12u, 700u);
    verify_client_control_test_check_counters_local(test, 0u, 0u);
    verify_client_control_test_check_counters_model(test, 1u, 0u);
}

static void verify_client_control_test_expect_refused(ctest_t *test, uint16_t ask_step) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    CHECK(test, verify_client_control_test_ask(7u, ask_step));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_FRAMECHECK_WANTED), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_OUTCALL_WANT), 1);
    CHECK(test, verify_client_bench_tick(&control_bench, 0u));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&control_bench, WORK_OUTCALL_REQUEST_BLOBS), 0);
    CHECK(test, verify_client_bench_find_last(&control_bench, WORK_OUTCALL_RESULT, &head, &payload));
    if (payload == NULL) return;
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, result.exchanged, 0);
    verify_client_control_test_check_counters_local(test, 0u, 0u);
    verify_client_control_test_check_counters_model(test, 0u, 0u);
}

static void t_verify_client_control_other_playbook_hash_uses_old_path(ctest_t *test) {
    CHECK(test, verify_client_control_test_open(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_control_test_step(control_hash_b, 2u, 1u, WORK_QID_LOCATE_CONTROL));
    CHECK(test, verify_client_bench_run_started(&control_bench, 7u, control_hash_a));
    verify_client_control_test_expect_refused(test, 2u);
}

static void t_verify_client_control_missing_record_uses_old_path(ctest_t *test) {
    CHECK(test, verify_client_control_test_open(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_control_test_step(control_hash_a, 3u, 1u, WORK_QID_LOCATE_CONTROL));
    CHECK(test, verify_client_bench_run_started(&control_bench, 7u, control_hash_a));
    verify_client_control_test_expect_refused(test, 2u);
}

static void t_verify_client_control_old_log_replays_byte_identically(ctest_t *test) {
    uint32_t outputs_before;
    CHECK(test, verify_client_control_test_open(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_bench_run_started(&control_bench, 7u, control_hash_a));
    CHECK(test, verify_client_control_test_ask(7u, 2u));
    CHECK(test, verify_client_bench_tick(&control_bench, 0u));
    memcpy(&control_saved, verify_client_bench_state(&control_bench), sizeof control_saved);
    outputs_before = verify_client_bench_output_count(&control_bench);
    CHECK(test, verify_client_bench_refold(&control_bench));
    CHECK_EQ_MEM(test, verify_client_bench_state(&control_bench), sizeof control_saved,
                 &control_saved, sizeof control_saved);
    CHECK_EQ_U64(test, verify_client_bench_output_count(&control_bench), outputs_before);
    CHECK_EQ_U64(test, verify_client_bench_state(&control_bench)->controls.valid, 0);
    CHECK_EQ_U64(test, verify_client_bench_state(&control_bench)->run.local_asked, 0);
}

static void t_verify_client_control_replay_gives_same_state(ctest_t *test) {
    uint32_t outputs_before;
    CHECK(test, verify_client_control_test_ready(NULL, 1u, WORK_QID_LOCATE_CONTROL));
    CHECK(test, verify_client_control_test_ask(7u, 2u));
    CHECK(test, verify_client_bench_framecheck_done(&control_bench, 1u, FRAMECHECK_MATCH));
    memcpy(&control_saved, verify_client_bench_state(&control_bench), sizeof control_saved);
    outputs_before = verify_client_bench_output_count(&control_bench);
    CHECK(test, verify_client_bench_refold(&control_bench));
    CHECK_EQ_MEM(test, verify_client_bench_state(&control_bench), sizeof control_saved,
                 &control_saved, sizeof control_saved);
    CHECK_EQ_U64(test, verify_client_bench_output_count(&control_bench), outputs_before);
    CHECK_EQ_U64(test, verify_client_bench_state(&control_bench)->controls.valid, 1);
}

static void t_verify_client_control_invalid_set_ignored_and_counted(ctest_t *test) {
    work_control_check bad;
    CHECK(test, verify_client_control_test_open(NULL));
    CHECK(test, verify_client_control_test_step(control_hash_a, 2u, 1u, WORK_QID_LOCATE_CONTROL));
    bad = verify_client_control_test_record(2u, 1u, WORK_QID_LOCATE_CONTROL);
    bad.width = 0u;
    CHECK(test, verify_client_bench_control_checks(&control_bench, control_hash_b, &bad, 1u));
    CHECK_EQ_U64(test, verify_client_bench_state(&control_bench)->controls.valid, 1);
    CHECK_EQ_U64(test, verify_client_bench_state(&control_bench)->controls.invalid_count, 1);
    CHECK_EQ_MEM(test, verify_client_bench_state(&control_bench)->controls.playbook_hash, WORK_HASH_BYTES,
                 control_hash_a, WORK_HASH_BYTES);
    bad = verify_client_control_test_record(64u, 1u, WORK_QID_LOCATE_CONTROL);
    CHECK(test, verify_client_bench_control_checks(&control_bench, control_hash_b, &bad, 1u));
    CHECK_EQ_U64(test, verify_client_bench_state(&control_bench)->controls.invalid_count, 2);
    CHECK_EQ_MEM(test, verify_client_bench_state(&control_bench)->controls.playbook_hash, WORK_HASH_BYTES,
                 control_hash_a, WORK_HASH_BYTES);
    CHECK(test, verify_client_control_test_step(control_hash_b, 3u, 1u, WORK_QID_LOCATE_CONTROL));
    CHECK_EQ_MEM(test, verify_client_bench_state(&control_bench)->controls.playbook_hash, WORK_HASH_BYTES,
                 control_hash_b, WORK_HASH_BYTES);
    CHECK_EQ_U64(test, verify_client_bench_state(&control_bench)->controls.count, 1);
    CHECK_EQ_U64(test, verify_client_bench_state(&control_bench)->controls.invalid_count, 2);
}

static void t_verify_client_control_counters_reset_per_run(ctest_t *test) {
    CHECK(test, verify_client_control_test_ready(NULL, 1u, WORK_QID_LOCATE_CONTROL));
    CHECK(test, verify_client_control_test_ask(7u, 2u));
    CHECK(test, verify_client_bench_framecheck_done(&control_bench, 1u, FRAMECHECK_MATCH));
    verify_client_control_test_check_counters_local(test, 1u, 1u);
    verify_client_control_test_check_counters_model(test, 0u, 0u);
    CHECK(test, verify_client_bench_run_started(&control_bench, 8u, control_hash_a));
    verify_client_control_test_check_counters_local(test, 0u, 0u);
    verify_client_control_test_check_counters_model(test, 0u, 0u);
}

CTEST_SUITE("verify_client_control",
            {"verify_client_control_crop_match_gives_centre_point",
             t_verify_client_control_crop_match_gives_centre_point_without_outside_call},
            {"verify_client_control_crop_miss_fallback_sends_label",
             t_verify_client_control_crop_miss_with_fallback_asks_model_with_label},
            {"verify_client_control_crop_error_with_fallback_asks_model",
             t_verify_client_control_crop_error_with_fallback_asks_model},
            {"verify_client_control_model_point_outside_frame_is_bad_reply",
             t_verify_client_control_model_point_outside_frame_is_bad_reply},
            {"verify_client_control_crop_miss_without_fallback_answers_no",
             t_verify_client_control_crop_miss_without_fallback_answers_no},
            {"verify_client_control_fallback_only_goes_straight_to_model",
             t_verify_client_control_fallback_only_goes_straight_to_model},
            {"verify_client_control_other_playbook_hash_uses_old_path",
             t_verify_client_control_other_playbook_hash_uses_old_path},
            {"verify_client_control_missing_record_uses_old_path",
             t_verify_client_control_missing_record_uses_old_path},
            {"verify_client_control_old_log_replays_byte_identically",
             t_verify_client_control_old_log_replays_byte_identically},
            {"verify_client_control_replay_gives_same_state",
             t_verify_client_control_replay_gives_same_state},
            {"verify_client_control_invalid_set_ignored_and_counted",
             t_verify_client_control_invalid_set_ignored_and_counted},
            {"verify_client_control_counters_reset_per_run",
             t_verify_client_control_counters_reset_per_run})
