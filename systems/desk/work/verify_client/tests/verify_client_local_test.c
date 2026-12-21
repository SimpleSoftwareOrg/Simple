#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "systems/desk/work/verify_client/tests/verify_client_bench.h"
#include "systems/desk/work/verify_client/verify_client.h"

static verify_client_bench local_bench;
static uint8_t local_frame_hash[WORK_HASH_BYTES];
static uint8_t local_hash_a[WORK_HASH_BYTES];
static uint8_t local_hash_b[WORK_HASH_BYTES];
static work_screen_check local_records[WORK_SCREEN_CHECKS_MAX];
static verify_client_state local_saved_state;
static unsigned char local_frame_data[] = {0x89u, 0x50u, 0x4Eu, 0x47u, 0x55u, 0x66u, 0x77u};

static work_screen_check local_record_hash(uint16_t step_index) {
    work_screen_check record;
    memset(&record, 0, sizeof record);
    record.step_index = step_index;
    record.kind = WORK_SCREEN_KIND_HASH;
    record.left = 10u;
    record.top = 20u;
    record.width = 100u;
    record.height = 80u;
    verify_client_bench_fill(record.ref_hash, WORK_HASH_BYTES, 41u);
    return record;
}

static work_screen_check local_record_crop(uint16_t step_index) {
    work_screen_check record;
    memset(&record, 0, sizeof record);
    record.step_index = step_index;
    record.kind = WORK_SCREEN_KIND_CROP;
    record.tol_pct = 5u;
    record.delta = 9u;
    record.left = 30u;
    record.top = 40u;
    record.width = 60u;
    record.height = 50u;
    verify_client_bench_fill(record.ref_hash, WORK_HASH_BYTES, 43u);
    return record;
}

static bool local_setup(const verify_client_codec *codec) {
    verify_client_bench_fill(local_hash_a, WORK_HASH_BYTES, 17u);
    verify_client_bench_fill(local_hash_b, WORK_HASH_BYTES, 29u);
    if (!verify_client_bench_open(&local_bench, codec)) return false;
    verify_client_bench_add_blob(&local_bench, local_frame_data, sizeof local_frame_data, local_frame_hash);
    return true;
}

static bool local_prepare_checks(const uint8_t hash[WORK_HASH_BYTES], bool with_crop) {
    local_records[0] = local_record_hash(2u);
    if (with_crop) {
        local_records[1] = local_record_crop(2u);
        return verify_client_bench_screen_checks(&local_bench, hash, local_records, 2u);
    }
    return verify_client_bench_screen_checks(&local_bench, hash, local_records, 1u);
}

static bool local_ask(uint32_t run_id, uint16_t step_index, uint8_t question_code) {
    verify_client_bench_ask_spec spec = {.run_id = run_id, .step_index = step_index,
                                         .question_code = question_code, .field_code = WORK_FIELD_NONE};
    memcpy(spec.frame_hash, local_frame_hash, WORK_HASH_BYTES);
    return verify_client_bench_ask(&local_bench, &spec);
}

static bool local_last_wanted(ctest_t *test, framecheck_wanted *wanted) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, verify_client_bench_find_last(&local_bench, WORK_FRAMECHECK_WANTED, &head, &payload));
    if (payload == NULL) return false;
    CHECK_EQ_U64(test, head.len, sizeof *wanted);
    memcpy(wanted, payload, sizeof *wanted);
    return true;
}

static bool local_last_replied(ctest_t *test, work_verify_replied *replied) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, verify_client_bench_find_last(&local_bench, WORK_VERIFY_REPLIED, &head, &payload));
    if (payload == NULL) return false;
    CHECK_EQ_U64(test, head.len, sizeof *replied);
    memcpy(replied, payload, sizeof *replied);
    return true;
}

static bool local_last_usage(ctest_t *test, work_verify_usage *usage) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, verify_client_bench_find_last(&local_bench, WORK_VERIFY_USAGE, &head, &payload));
    if (payload == NULL) return false;
    CHECK_EQ_U64(test, head.len, sizeof *usage);
    memcpy(usage, payload, sizeof *usage);
    return true;
}

static bool local_send_answer(uint64_t go_seq, const char *body) {
    verify_client_bench_answer_spec spec = {.go_seq = go_seq, .body = body,
                                            .body_len = (uint32_t)strlen(body), .status = 200u,
                                            .outcome = 0u, .exchanged = 1u, .in_blob = 0u};
    return verify_client_bench_answered(&local_bench, &spec);
}

static void local_check_asked_matched(ctest_t *test, uint32_t asked, uint32_t matched) {
    const verify_client_state *state = verify_client_bench_state(&local_bench);
    CHECK_EQ_U64(test, verify_client_local_asked(state), asked);
    CHECK_EQ_U64(test, verify_client_local_matched(state), matched);
}

static void local_check_model_no(ctest_t *test, uint32_t model, uint32_t answered_no) {
    const verify_client_state *state = verify_client_bench_state(&local_bench);
    CHECK_EQ_U64(test, verify_client_local_model(state), model);
    CHECK_EQ_U64(test, verify_client_local_no(state), answered_no);
}

static void local_check_hash_wanted(ctest_t *test, uint64_t request_num) {
    framecheck_wanted wanted;
    CHECK(test, local_last_wanted(test, &wanted));
    CHECK_EQ_U64(test, wanted.request_num, request_num);
    CHECK_EQ_U64(test, wanted.kind, FRAMECHECK_KIND_HASH);
    CHECK_EQ_MEM(test, wanted.frame_hash, WORK_HASH_BYTES, local_frame_hash, WORK_HASH_BYTES);
    CHECK_EQ_MEM(test, wanted.ref_hash, WORK_HASH_BYTES, local_records[0].ref_hash, WORK_HASH_BYTES);
    CHECK_EQ_U64(test, wanted.left, 10);
    CHECK_EQ_U64(test, wanted.top, 20);
    CHECK_EQ_U64(test, wanted.width, 100);
    CHECK_EQ_U64(test, wanted.height, 80);
}

static void local_check_replied(ctest_t *test, uint8_t question_code, uint8_t answer_code) {
    work_verify_replied replied;
    CHECK(test, local_last_replied(test, &replied));
    CHECK_EQ_U64(test, replied.run_id, 7);
    CHECK_EQ_U64(test, replied.step_index, 2);
    CHECK_EQ_U64(test, replied.question_code, question_code);
    CHECK_EQ_U64(test, replied.question_kind, WORK_QKIND_STEP);
    CHECK_EQ_U64(test, replied.answer_code, answer_code);
    CHECK_EQ_MEM(test, replied.frame_hash, WORK_HASH_BYTES, local_frame_hash, WORK_HASH_BYTES);
}

static bool local_drive_both_miss(uint8_t question_code) {
    if (!local_ask(7u, 2u, question_code)) return false;
    if (!verify_client_bench_framecheck_done(&local_bench, 1u, FRAMECHECK_NO_MATCH)) return false;
    return verify_client_bench_framecheck_done(&local_bench, 2u, FRAMECHECK_NO_MATCH);
}

static void local_finish_model_answer(ctest_t *test, const char *body) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request_blobs fixed;
    work_verify_usage usage;
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_OUTCALL_REQUEST_BLOBS), 1);
    CHECK(test, verify_client_bench_find_last(&local_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload));
    if (payload == NULL) return;
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.blob_bytes[0], sizeof local_frame_data);
    CHECK(test, local_send_answer(fixed.go_seq, body));
    local_check_replied(test, WORK_QID_SCREEN_MATCHES, WORK_VERIFY_YES);
    CHECK(test, local_last_usage(test, &usage));
    CHECK_EQ_U64(test, usage.tokens_in, 12);
    CHECK_EQ_U64(test, usage.tokens_out, 5);
}

static void t_verify_client_local_hash_match_passes_with_no_outside_call(ctest_t *test) {
    CHECK(test, local_setup(NULL));
    CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
    CHECK(test, local_prepare_checks(local_hash_a, false));
    CHECK(test, local_ask(7u, 2u, WORK_QID_SCREEN_MATCHES));
    CHECK_EQ_U64(test, verify_client_bench_output_count(&local_bench), 1);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_OUTCALL_WANT), 0);
    local_check_hash_wanted(test, 1u);
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 1u, FRAMECHECK_MATCH));
    local_check_replied(test, WORK_QID_SCREEN_MATCHES, WORK_VERIFY_YES);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_VERIFY_USAGE), 0);
    local_check_asked_matched(test, 1u, 1u);
    local_check_model_no(test, 0u, 0u);
    CHECK_EQ_U64(test, verify_client_local_run_id(verify_client_bench_state(&local_bench)), 7);
}

static void t_verify_client_local_hash_miss_then_crop_match_passes(ctest_t *test) {
    framecheck_wanted wanted;
    CHECK(test, local_setup(NULL));
    CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
    CHECK(test, local_prepare_checks(local_hash_a, true));
    CHECK(test, local_ask(7u, 2u, WORK_QID_SCREEN_MATCHES));
    local_check_hash_wanted(test, 1u);
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 1u, FRAMECHECK_NO_MATCH));
    CHECK(test, local_last_wanted(test, &wanted));
    CHECK_EQ_U64(test, wanted.request_num, 2);
    CHECK_EQ_U64(test, wanted.kind, FRAMECHECK_KIND_CROP);
    CHECK_EQ_U64(test, wanted.tol_pct, 5);
    CHECK_EQ_U64(test, wanted.delta, 9);
    CHECK_EQ_MEM(test, wanted.ref_hash, WORK_HASH_BYTES, local_records[1].ref_hash, WORK_HASH_BYTES);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_VERIFY_REPLIED), 0);
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 2u, FRAMECHECK_MATCH));
    local_check_replied(test, WORK_QID_SCREEN_MATCHES, WORK_VERIFY_YES);
    local_check_asked_matched(test, 2u, 1u);
    local_check_model_no(test, 0u, 0u);
}

static void t_verify_client_local_both_miss_with_model_question_uses_model(ctest_t *test) {
    const char *body = "in=12 out=5 refused=0\n{\"answer\":\"yes\"}";
    framecheck_wanted wanted;
    CHECK(test, local_setup(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
    CHECK(test, local_prepare_checks(local_hash_a, true));
    CHECK(test, verify_client_bench_screen_frame(&local_bench, local_frame_hash, sizeof local_frame_data));
    CHECK(test, local_ask(7u, 2u, WORK_QID_SCREEN_MATCHES));
    local_check_hash_wanted(test, 1u);
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 1u, FRAMECHECK_NO_MATCH));
    CHECK(test, local_last_wanted(test, &wanted));
    CHECK_EQ_U64(test, wanted.request_num, 2);
    CHECK_EQ_U64(test, wanted.kind, FRAMECHECK_KIND_CROP);
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 2u, FRAMECHECK_NO_MATCH));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_FRAMECHECK_WANTED), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_OUTCALL_WANT), 1);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_VERIFY_REPLIED), 0);
    CHECK(test, verify_client_bench_tick(&local_bench, 0u));
    local_finish_model_answer(test, body);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_OUTCALL_REQUEST_BLOBS), 0);
    local_check_asked_matched(test, 2u, 0u);
    local_check_model_no(test, 1u, 0u);
}

static void t_verify_client_local_both_miss_without_model_answers_no(ctest_t *test) {
    CHECK(test, local_setup(NULL));
    CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
    CHECK(test, local_prepare_checks(local_hash_a, true));
    CHECK(test, local_drive_both_miss(WORK_QID_NONE));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_FRAMECHECK_WANTED), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_OUTCALL_WANT), 0);
    local_check_replied(test, WORK_QID_NONE, WORK_VERIFY_NO);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_VERIFY_USAGE), 0);
    local_check_asked_matched(test, 2u, 0u);
    local_check_model_no(test, 0u, 1u);
}

static void t_verify_client_local_error_outcomes_fall_to_next_check(ctest_t *test) {
    for (uint8_t outcome = FRAMECHECK_FRAME_MISSING; outcome <= FRAMECHECK_REQUEST_BAD; outcome++) {
        framecheck_wanted wanted;
        CHECK(test, local_setup(NULL));
        CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
        CHECK(test, local_prepare_checks(local_hash_a, true));
        CHECK(test, local_ask(7u, 2u, WORK_QID_SCREEN_MATCHES));
        CHECK(test, verify_client_bench_framecheck_done(&local_bench, 1u, outcome));
        CHECK(test, local_last_wanted(test, &wanted));
        CHECK_EQ_U64(test, wanted.request_num, 2);
        CHECK_EQ_U64(test, wanted.kind, FRAMECHECK_KIND_CROP);
        CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_VERIFY_REPLIED), 0);
        CHECK(test, verify_client_bench_framecheck_done(&local_bench, 2u, FRAMECHECK_MATCH));
        local_check_replied(test, WORK_QID_SCREEN_MATCHES, WORK_VERIFY_YES);
    }
}

static void t_verify_client_local_stale_or_unknown_request_ignored(ctest_t *test) {
    CHECK(test, local_setup(NULL));
    CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
    CHECK(test, local_prepare_checks(local_hash_a, false));
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 9u, FRAMECHECK_MATCH));
    CHECK_EQ_U64(test, verify_client_bench_output_count(&local_bench), 0);
    CHECK(test, local_ask(7u, 2u, WORK_QID_SCREEN_MATCHES));
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 2u, FRAMECHECK_MATCH));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_VERIFY_REPLIED), 0);
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 1u, FRAMECHECK_MATCH));
    local_check_replied(test, WORK_QID_SCREEN_MATCHES, WORK_VERIFY_YES);
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 1u, FRAMECHECK_MATCH));
    CHECK_EQ_U64(test, verify_client_bench_output_count(&local_bench), 0);
    local_check_asked_matched(test, 1u, 1u);
    local_check_model_no(test, 0u, 0u);
}

static void t_verify_client_local_other_playbook_hash_uses_old_path(ctest_t *test) {
    CHECK(test, local_setup(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
    CHECK(test, local_prepare_checks(local_hash_b, true));
    CHECK(test, local_ask(7u, 2u, WORK_QID_SCREEN_MATCHES));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_FRAMECHECK_WANTED), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_OUTCALL_WANT), 1);
    CHECK(test, verify_client_bench_tick(&local_bench, 0u));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_OUTCALL_REQUEST_BLOBS), 1);
    local_check_asked_matched(test, 0u, 0u);
    local_check_model_no(test, 0u, 0u);
}

static void t_verify_client_local_replay_gives_same_state_no_new_emission(ctest_t *test) {
    uint32_t outputs_before;
    CHECK(test, local_setup(NULL));
    CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
    CHECK(test, local_prepare_checks(local_hash_a, true));
    CHECK(test, local_ask(7u, 2u, WORK_QID_SCREEN_MATCHES));
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 1u, FRAMECHECK_MATCH));
    memcpy(&local_saved_state, verify_client_bench_state(&local_bench), sizeof local_saved_state);
    outputs_before = verify_client_bench_output_count(&local_bench);
    CHECK(test, verify_client_bench_refold(&local_bench));
    CHECK_EQ_MEM(test, verify_client_bench_state(&local_bench), sizeof local_saved_state,
                 &local_saved_state, sizeof local_saved_state);
    CHECK_EQ_U64(test, verify_client_bench_output_count(&local_bench), outputs_before);
}

static void t_verify_client_local_old_log_replays_byte_identically(ctest_t *test) {
    const char *body = "in=1 out=1 refused=0\n{\"answer\":\"yes\"}";
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request_blobs fixed;
    uint32_t outputs_before;
    CHECK(test, local_setup(verify_client_bench_scripted_codec()));
    CHECK(test, local_ask(7u, 2u, WORK_QID_SCREEN_MATCHES));
    CHECK(test, verify_client_bench_tick(&local_bench, 0u));
    CHECK(test, verify_client_bench_find_last(&local_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload));
    if (payload == NULL) return;
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.blob_bytes[0], sizeof local_frame_data);
    CHECK(test, local_send_answer(fixed.go_seq, body));
    memcpy(&local_saved_state, verify_client_bench_state(&local_bench), sizeof local_saved_state);
    outputs_before = verify_client_bench_output_count(&local_bench);
    CHECK(test, verify_client_bench_refold(&local_bench));
    CHECK_EQ_MEM(test, verify_client_bench_state(&local_bench), sizeof local_saved_state,
                 &local_saved_state, sizeof local_saved_state);
    CHECK_EQ_U64(test, verify_client_bench_output_count(&local_bench), outputs_before);
    CHECK_EQ_U64(test, verify_client_bench_state(&local_bench)->checks.valid, 0);
    CHECK_EQ_U64(test, verify_client_bench_state(&local_bench)->run.valid, 0);
}

static void t_verify_client_local_invalid_screen_checks_ignored_and_counted(ctest_t *test) {
    work_screen_check bad;
    CHECK(test, local_setup(NULL));
    CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
    CHECK(test, local_prepare_checks(local_hash_a, false));
    bad = local_record_hash(2u);
    bad.width = 0u;
    CHECK(test, verify_client_bench_screen_checks(&local_bench, local_hash_b, &bad, 1u));
    CHECK_EQ_U64(test, verify_client_bench_state(&local_bench)->checks.valid, 1);
    CHECK_EQ_U64(test, verify_client_bench_state(&local_bench)->checks.invalid_count, 1);
    CHECK_EQ_MEM(test, verify_client_bench_state(&local_bench)->checks.playbook_hash, WORK_HASH_BYTES,
                 local_hash_a, WORK_HASH_BYTES);
    local_records[0] = local_record_hash(3u);
    CHECK(test, verify_client_bench_screen_checks(&local_bench, local_hash_b, local_records, 1u));
    CHECK_EQ_MEM(test, verify_client_bench_state(&local_bench)->checks.playbook_hash, WORK_HASH_BYTES,
                 local_hash_b, WORK_HASH_BYTES);
    CHECK_EQ_U64(test, verify_client_bench_state(&local_bench)->checks.count, 1);
    CHECK_EQ_U64(test, verify_client_bench_state(&local_bench)->checks.invalid_count, 1);
}

static void t_verify_client_local_zero_question_without_record_ignored(ctest_t *test) {
    CHECK(test, local_setup(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
    CHECK(test, local_prepare_checks(local_hash_a, false));
    CHECK(test, local_ask(7u, 1u, WORK_QID_NONE));
    CHECK_EQ_U64(test, verify_client_bench_output_count(&local_bench), 0);
    CHECK_EQ_U64(test, verify_client_bench_state(&local_bench)->items[0].used, 0);
    CHECK_EQ_U64(test, verify_client_bench_state(&local_bench)->pending.active, 0);
}

static void t_verify_client_local_readback_and_landmark_keep_old_path(ctest_t *test) {
    CHECK(test, local_setup(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
    CHECK(test, local_prepare_checks(local_hash_a, true));
    CHECK(test, local_ask(7u, 2u, WORK_QID_READBACK_OUTCOME));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_FRAMECHECK_WANTED), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_OUTCALL_WANT), 1);
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 1u, FRAMECHECK_MATCH));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_VERIFY_REPLIED), 0);
    CHECK(test, local_ask(WORK_LANDMARK_RUN_ID, 2u, WORK_QID_SESSION_ALIVE));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_FRAMECHECK_WANTED), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&local_bench, WORK_OUTCALL_WANT), 1);
}

static void t_verify_client_local_selectors_follow_active_or_last_run(ctest_t *test) {
    CHECK(test, local_setup(NULL));
    CHECK(test, verify_client_bench_run_started(&local_bench, 7u, local_hash_a));
    CHECK(test, local_prepare_checks(local_hash_a, false));
    CHECK(test, local_ask(7u, 2u, WORK_QID_SCREEN_MATCHES));
    CHECK(test, verify_client_bench_framecheck_done(&local_bench, 1u, FRAMECHECK_MATCH));
    local_check_asked_matched(test, 1u, 1u);
    local_check_model_no(test, 0u, 0u);
    CHECK(test, verify_client_bench_run_started(&local_bench, 8u, local_hash_a));
    local_check_asked_matched(test, 0u, 0u);
    local_check_model_no(test, 0u, 0u);
    CHECK_EQ_U64(test, verify_client_local_run_id(verify_client_bench_state(&local_bench)), 8);
}

CTEST_SUITE("verify_client_local",
            {"verify_client_local_hash_match_passes_with_no_outside_call",
             t_verify_client_local_hash_match_passes_with_no_outside_call},
            {"verify_client_local_hash_miss_then_crop_match_passes",
             t_verify_client_local_hash_miss_then_crop_match_passes},
            {"verify_client_local_both_miss_with_model_question_uses_model",
             t_verify_client_local_both_miss_with_model_question_uses_model},
            {"verify_client_local_both_miss_without_model_answers_no",
             t_verify_client_local_both_miss_without_model_answers_no},
            {"verify_client_local_error_outcomes_fall_to_next_check",
             t_verify_client_local_error_outcomes_fall_to_next_check},
            {"verify_client_local_stale_or_unknown_request_ignored",
             t_verify_client_local_stale_or_unknown_request_ignored},
            {"verify_client_local_other_playbook_hash_uses_old_path",
             t_verify_client_local_other_playbook_hash_uses_old_path},
            {"verify_client_local_replay_gives_same_state_no_new_emission",
             t_verify_client_local_replay_gives_same_state_no_new_emission},
            {"verify_client_local_old_log_replays_byte_identically",
             t_verify_client_local_old_log_replays_byte_identically},
            {"verify_client_local_invalid_screen_checks_ignored_and_counted",
             t_verify_client_local_invalid_screen_checks_ignored_and_counted},
            {"verify_client_local_zero_question_without_record_ignored",
             t_verify_client_local_zero_question_without_record_ignored},
            {"verify_client_local_readback_and_landmark_keep_old_path",
             t_verify_client_local_readback_and_landmark_keep_old_path},
            {"verify_client_local_selectors_follow_active_or_last_run",
             t_verify_client_local_selectors_follow_active_or_last_run})
