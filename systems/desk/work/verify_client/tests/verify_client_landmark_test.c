#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "systems/desk/work/verify_client/tests/verify_client_bench.h"
#include "systems/desk/work/verify_client/verify_client.h"

static verify_client_bench landmark_test_bench;
static verify_client_state landmark_test_saved;
static uint8_t landmark_test_frame_hash[WORK_HASH_BYTES];
static uint8_t landmark_test_hash_a[WORK_HASH_BYTES];
static uint8_t landmark_test_hash_b[WORK_HASH_BYTES];
static work_step landmark_test_steps[4];
static unsigned char landmark_test_frame_data[] = {0x89u, 0x50u, 0x4Eu, 0x47u, 0x71u, 0x72u};
static unsigned char landmark_test_old_want[256];
static uint32_t landmark_test_old_want_len;

static work_screen_check verify_client_landmark_test_record(uint16_t step_index, uint8_t kind, uint8_t seed) {
    work_screen_check record;
    memset(&record, 0, sizeof record);
    record.step_index = step_index;
    record.kind = kind;
    if (kind == WORK_SCREEN_KIND_CROP) {
        record.tol_pct = 5u;
        record.delta = 9u;
    }
    record.left = 10u;
    record.top = 20u;
    record.width = 100u;
    record.height = 80u;
    verify_client_bench_fill(record.ref_hash, WORK_HASH_BYTES, seed);
    return record;
}

static bool verify_client_landmark_test_open(const verify_client_codec *codec) {
    verify_client_bench_fill(landmark_test_frame_hash, WORK_HASH_BYTES, 11u);
    verify_client_bench_fill(landmark_test_hash_a, WORK_HASH_BYTES, 17u);
    verify_client_bench_fill(landmark_test_hash_b, WORK_HASH_BYTES, 29u);
    if (!verify_client_bench_open(&landmark_test_bench, codec)) return false;
    verify_client_bench_add_blob(&landmark_test_bench, landmark_test_frame_data,
                                 (uint32_t)sizeof landmark_test_frame_data, landmark_test_frame_hash);
    return true;
}

static bool verify_client_landmark_test_checks(const uint8_t hash[WORK_HASH_BYTES], uint16_t step_index) {
    work_screen_check records[2];
    records[0] = verify_client_landmark_test_record(step_index, WORK_SCREEN_KIND_HASH, 41u);
    return verify_client_bench_screen_checks(&landmark_test_bench, hash, records, 1u);
}

static bool verify_client_landmark_test_playbook(const uint8_t hash[WORK_HASH_BYTES], uint16_t step_index,
                                                 uint8_t mode) {
    memset(landmark_test_steps, 0, sizeof landmark_test_steps);
    for (uint32_t index = 0u; index < 4u; index++) {
        landmark_test_steps[index].kind = WORK_STEP_WAIT;
        landmark_test_steps[index].cap_ticks = 10u;
    }
    if (mode == 1u) landmark_test_steps[step_index].flags = WORK_STEP_FLAG_LANDMARK;
    if (mode == 2u) landmark_test_steps[step_index].question_code = WORK_QID_SESSION_ALIVE;
    return verify_client_bench_playbook_loaded(&landmark_test_bench, hash, landmark_test_steps, 4u);
}

static bool verify_client_landmark_test_ready(const verify_client_codec *codec,
                                              const uint8_t request_hash[WORK_HASH_BYTES], uint8_t mode) {
    if (!verify_client_landmark_test_open(codec)) return false;
    if (!verify_client_bench_run_started(&landmark_test_bench, 7u, landmark_test_hash_a)) return false;
    if (!verify_client_landmark_test_playbook(landmark_test_hash_a, 3u, mode)) return false;
    if (!verify_client_landmark_test_checks(landmark_test_hash_a, 3u)) return false;
    return verify_client_bench_landmark_wanted(&landmark_test_bench, 1u, 1u, request_hash);
}

static bool verify_client_landmark_test_ask(uint16_t step_index, uint8_t question_code) {
    verify_client_bench_ask_spec spec = {.run_id = WORK_LANDMARK_RUN_ID, .step_index = step_index,
                                         .question_code = question_code, .field_code = WORK_FIELD_NONE};
    memcpy(spec.frame_hash, landmark_test_frame_hash, WORK_HASH_BYTES);
    return verify_client_bench_ask(&landmark_test_bench, &spec);
}

static void verify_client_landmark_test_check_wanted(ctest_t *test, uint64_t request_num) {
    ev_head head;
    const unsigned char *payload = NULL;
    framecheck_wanted wanted;
    CHECK(test, verify_client_bench_find_last(&landmark_test_bench, WORK_FRAMECHECK_WANTED, &head, &payload));
    if (payload == NULL) return;
    CHECK_EQ_U64(test, head.len, sizeof wanted);
    memcpy(&wanted, payload, sizeof wanted);
    CHECK_EQ_U64(test, wanted.request_num, request_num);
    CHECK_EQ_U64(test, wanted.kind, FRAMECHECK_KIND_HASH);
    CHECK_EQ_MEM(test, wanted.frame_hash, WORK_HASH_BYTES, landmark_test_frame_hash, WORK_HASH_BYTES);
    CHECK_EQ_U64(test, wanted.left, 10);
    CHECK_EQ_U64(test, wanted.top, 20);
    CHECK_EQ_U64(test, wanted.width, 100);
    CHECK_EQ_U64(test, wanted.height, 80);
}

static void verify_client_landmark_test_check_reply(ctest_t *test, uint16_t step_index,
                                                    uint8_t question_code, uint8_t answer_code) {
    ev_head head;
    const unsigned char *payload = NULL;
    work_verify_replied replied;
    CHECK(test, verify_client_bench_find_last(&landmark_test_bench, WORK_VERIFY_REPLIED, &head, &payload));
    if (payload == NULL) return;
    CHECK_EQ_U64(test, head.len, sizeof replied);
    memcpy(&replied, payload, sizeof replied);
    CHECK_EQ_U64(test, replied.question_kind, WORK_QKIND_LANDMARK);
    CHECK_EQ_U64(test, replied.run_id, WORK_LANDMARK_RUN_ID);
    CHECK_EQ_U64(test, replied.step_index, step_index);
    CHECK_EQ_U64(test, replied.question_code, question_code);
    CHECK_EQ_U64(test, replied.answer_code, answer_code);
    CHECK_EQ_MEM(test, replied.frame_hash, WORK_HASH_BYTES, landmark_test_frame_hash, WORK_HASH_BYTES);
}

static void verify_client_landmark_test_check_zero_counters(ctest_t *test) {
    const verify_client_state *state = verify_client_bench_state(&landmark_test_bench);
    CHECK_EQ_U64(test, verify_client_local_asked(state), 0);
    CHECK_EQ_U64(test, verify_client_local_matched(state), 0);
    CHECK_EQ_U64(test, verify_client_local_model(state), 0);
    CHECK_EQ_U64(test, verify_client_local_no(state), 0);
}

static void verify_client_landmark_test_expect_old_path(ctest_t *test) {
    CHECK(test, verify_client_landmark_test_ask(0u, WORK_QID_SESSION_ALIVE));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_FRAMECHECK_WANTED), 0u);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_OUTCALL_WANT), 1u);
}

static bool verify_client_landmark_test_send_answer(uint64_t go_seq, const char *body) {
    verify_client_bench_answer_spec spec = {.go_seq = go_seq, .body = body, .body_len = (uint32_t)strlen(body),
                                            .status = 200u, .outcome = 0u, .exchanged = 1u, .in_blob = 0u};
    return verify_client_bench_answered(&landmark_test_bench, &spec);
}

static void verify_client_landmark_test_check_usage(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    work_verify_usage usage;
    CHECK(test, verify_client_bench_find_last(&landmark_test_bench, WORK_VERIFY_USAGE, &head, &payload));
    if (payload == NULL) return;
    memcpy(&usage, payload, sizeof usage);
    CHECK_EQ_U64(test, usage.tokens_in, 12);
    CHECK_EQ_U64(test, usage.tokens_out, 5);
    CHECK_EQ_U64(test, usage.run_id, WORK_LANDMARK_RUN_ID);
    CHECK_EQ_U64(test, usage.answer_code, WORK_VERIFY_YES);
}

static void t_verify_client_landmark_hash_match_passes_without_outside_call(ctest_t *test) {
    CHECK(test, verify_client_landmark_test_ready(verify_client_bench_scripted_codec(), landmark_test_hash_a, 1u));
    CHECK(test, verify_client_landmark_test_ask(7u, WORK_QID_SESSION_ALIVE));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_FRAMECHECK_WANTED), 1u);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_OUTCALL_WANT), 0u);
    verify_client_landmark_test_check_wanted(test, 1u);
    CHECK(test, verify_client_bench_framecheck_done(&landmark_test_bench, 1u, FRAMECHECK_MATCH));
    verify_client_landmark_test_check_reply(test, 7u, WORK_QID_SESSION_ALIVE, WORK_VERIFY_YES);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_OUTCALL_WANT), 0u);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_VERIFY_USAGE), 0u);
    verify_client_landmark_test_check_zero_counters(test);
}

static void t_verify_client_landmark_flag_and_question_find_step(ctest_t *test) {
    for (uint8_t mode = 1u; mode <= 2u; mode++) {
        CHECK(test, verify_client_landmark_test_ready(verify_client_bench_scripted_codec(),
                                                      landmark_test_hash_a, mode));
        CHECK(test, verify_client_landmark_test_ask(0u, WORK_QID_SESSION_ALIVE));
        CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_FRAMECHECK_WANTED), 1u);
        CHECK(test, verify_client_bench_framecheck_done(&landmark_test_bench, 1u, FRAMECHECK_MATCH));
        verify_client_landmark_test_check_reply(test, 0u, WORK_QID_SESSION_ALIVE, WORK_VERIFY_YES);
    }
}

static void verify_client_landmark_test_model_answer(ctest_t *test, uint16_t ask_step) {
    const char body[] = "in=12 out=5 refused=0\n{\"answer\":\"yes\"}";
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request_blobs fixed;
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_OUTCALL_REQUEST_BLOBS), 1u);
    CHECK(test, verify_client_bench_find_last(&landmark_test_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload));
    if (payload == NULL) return;
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.blob_bytes[0], sizeof landmark_test_frame_data);
    CHECK(test, verify_client_landmark_test_send_answer(fixed.go_seq, body));
    verify_client_landmark_test_check_reply(test, ask_step, WORK_QID_SESSION_ALIVE, WORK_VERIFY_YES);
    verify_client_landmark_test_check_usage(test);
}

static void t_verify_client_landmark_undecided_picture_asks_the_model(ctest_t *test) {
    const verify_client_state *state;
    CHECK(test, verify_client_landmark_test_ready(verify_client_bench_scripted_codec(), landmark_test_hash_a, 1u));
    CHECK(test, verify_client_bench_screen_frame(&landmark_test_bench, landmark_test_frame_hash,
                                                 (uint32_t)sizeof landmark_test_frame_data));
    CHECK(test, verify_client_landmark_test_ask(5u, WORK_QID_SESSION_ALIVE));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_FRAMECHECK_WANTED), 1u);
    CHECK(test, verify_client_bench_framecheck_done(&landmark_test_bench, 1u, FRAMECHECK_REF_MISSING));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_FRAMECHECK_WANTED), 0u);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_OUTCALL_WANT), 1u);
    state = verify_client_bench_state(&landmark_test_bench);
    CHECK_EQ_U64(test, state->pending.active, 0);
    CHECK_EQ_U64(test, state->items[0].used, 1);
    CHECK_EQ_U64(test, state->items[0].question_kind, WORK_QKIND_LANDMARK);
    CHECK(test, verify_client_bench_tick(&landmark_test_bench, 0u));
    verify_client_landmark_test_model_answer(test, 5u);
    verify_client_landmark_test_check_zero_counters(test);
}

static void t_verify_client_landmark_refused_picture_never_asks_the_model(ctest_t *test) {
    CHECK(test, verify_client_landmark_test_ready(verify_client_bench_scripted_codec(), landmark_test_hash_a, 1u));
    CHECK(test, verify_client_landmark_test_ask(5u, WORK_QID_SESSION_ALIVE));
    CHECK(test, verify_client_bench_framecheck_done(&landmark_test_bench, 1u, FRAMECHECK_NO_MATCH));
    verify_client_landmark_test_check_reply(test, 5u, WORK_QID_SESSION_ALIVE, WORK_VERIFY_NO);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_OUTCALL_WANT), 0u);
    CHECK_EQ_U64(test, verify_client_bench_state(&landmark_test_bench)->items[0].used, 0);
}

static void t_verify_client_landmark_miss_without_model_question_answers_no(ctest_t *test) {
    CHECK(test, verify_client_landmark_test_ready(verify_client_bench_scripted_codec(), landmark_test_hash_a, 1u));
    CHECK(test, verify_client_landmark_test_ask(6u, WORK_QID_NONE));
    CHECK(test, verify_client_bench_framecheck_done(&landmark_test_bench, 1u, FRAMECHECK_NO_MATCH));
    verify_client_landmark_test_check_reply(test, 6u, WORK_QID_NONE, WORK_VERIFY_NO);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_OUTCALL_WANT), 0u);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_VERIFY_USAGE), 0u);
    verify_client_landmark_test_check_zero_counters(test);
}

static void t_verify_client_landmark_refusal_outlives_a_second_check(ctest_t *test) {
    work_screen_check records[2] = {verify_client_landmark_test_record(3u, WORK_SCREEN_KIND_HASH, 41u),
                                    verify_client_landmark_test_record(3u, WORK_SCREEN_KIND_CROP, 43u)};
    CHECK(test, verify_client_landmark_test_ready(verify_client_bench_scripted_codec(), landmark_test_hash_a, 1u));
    CHECK(test, verify_client_bench_screen_checks(&landmark_test_bench, landmark_test_hash_a, records, 2u));
    CHECK(test, verify_client_landmark_test_ask(5u, WORK_QID_SESSION_ALIVE));
    CHECK(test, verify_client_bench_framecheck_done(&landmark_test_bench, 1u, FRAMECHECK_NO_MATCH));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_FRAMECHECK_WANTED), 1u);
    CHECK(test, verify_client_bench_framecheck_done(&landmark_test_bench, 2u, FRAMECHECK_REF_MISSING));
    verify_client_landmark_test_check_reply(test, 5u, WORK_QID_SESSION_ALIVE, WORK_VERIFY_NO);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_OUTCALL_WANT), 0u);
}

static void verify_client_landmark_test_capture_want(ctest_t *test, ev_head *out_head,
                                                     const unsigned char **out_payload) {
    CHECK(test, verify_client_bench_find_last(&landmark_test_bench, WORK_OUTCALL_WANT, out_head, out_payload));
    if (*out_payload == NULL) return;
    CHECK(test, out_head->len <= sizeof landmark_test_old_want);
    if (out_head->len > sizeof landmark_test_old_want) return;
    memcpy(landmark_test_old_want, *out_payload, out_head->len);
    landmark_test_old_want_len = out_head->len;
}

static void t_verify_client_landmark_other_playbook_hash_uses_old_path(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, verify_client_landmark_test_ready(verify_client_bench_scripted_codec(), landmark_test_hash_b, 1u));
    CHECK(test, verify_client_landmark_test_ask(0u, WORK_QID_SESSION_ALIVE));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_FRAMECHECK_WANTED), 0u);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_OUTCALL_WANT), 1u);
    verify_client_landmark_test_capture_want(test, &head, &payload);
    CHECK(test, verify_client_landmark_test_open(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_landmark_test_ask(0u, WORK_QID_SESSION_ALIVE));
    CHECK(test, verify_client_bench_find_last(&landmark_test_bench, WORK_OUTCALL_WANT, &head, &payload));
    CHECK(test, payload != NULL && head.len == landmark_test_old_want_len);
    if (payload != NULL && head.len == landmark_test_old_want_len) {
        CHECK_EQ_MEM(test, payload, head.len, landmark_test_old_want, head.len);
    }
}

static bool verify_client_landmark_test_clear_apply(uint8_t clear_kind) {
    if (clear_kind == 1u) {
        return verify_client_bench_landmark_replied(&landmark_test_bench, landmark_test_frame_hash,
                                                    0u, WORK_VERIFY_YES);
    }
    if (clear_kind == 2u) return verify_client_bench_console_locked(&landmark_test_bench);
    if (clear_kind == 3u) return verify_client_bench_console_unlocked(&landmark_test_bench);
    if (clear_kind == 4u) return verify_client_bench_screen_refused(&landmark_test_bench);
    if (clear_kind == 5u) return verify_client_bench_run_started(&landmark_test_bench, 7u, landmark_test_hash_a);
    if (clear_kind == 6u) return verify_client_bench_restart(&landmark_test_bench, 1u);
    if (clear_kind == 7u) return verify_client_landmark_test_playbook(landmark_test_hash_a, 3u, 0u);
    return false;
}

static void t_verify_client_landmark_check_end_events_clear_request(ctest_t *test) {
    for (uint8_t clear_kind = 1u; clear_kind <= 7u; clear_kind++) {
        CHECK(test, verify_client_landmark_test_ready(verify_client_bench_scripted_codec(),
                                                      landmark_test_hash_a, 1u));
        CHECK(test, verify_client_landmark_test_clear_apply(clear_kind));
        verify_client_landmark_test_expect_old_path(test);
    }
}

static void t_verify_client_landmark_timeout_ticks_clear_request(ctest_t *test) {
    CHECK(test, verify_client_landmark_test_ready(verify_client_bench_scripted_codec(), landmark_test_hash_a, 1u));
    CHECK(test, verify_client_bench_landmark_frame(&landmark_test_bench, landmark_test_frame_hash,
                                                   (uint32_t)sizeof landmark_test_frame_data));
    CHECK(test, verify_client_bench_tick(&landmark_test_bench, 0u));
    CHECK(test, verify_client_bench_tick(&landmark_test_bench, 4u));
    verify_client_landmark_test_expect_old_path(test);
    CHECK(test, verify_client_landmark_test_ready(verify_client_bench_scripted_codec(), landmark_test_hash_a, 1u));
    CHECK(test, verify_client_bench_landmark_frame(&landmark_test_bench, landmark_test_frame_hash,
                                                   (uint32_t)sizeof landmark_test_frame_data));
    CHECK(test, verify_client_bench_work_tick(&landmark_test_bench, 5u));
    verify_client_landmark_test_expect_old_path(test);
}

static void t_verify_client_landmark_playbook_table_is_bounded(ctest_t *test) {
    uint8_t first[WORK_HASH_BYTES];
    CHECK(test, verify_client_landmark_test_open(verify_client_bench_scripted_codec()));
    for (uint8_t seed = 1u; seed <= 9u; seed++) {
        verify_client_bench_fill(first, WORK_HASH_BYTES, seed);
        CHECK(test, verify_client_landmark_test_playbook(first, 3u, 1u));
    }
    verify_client_bench_fill(first, WORK_HASH_BYTES, 1u);
    CHECK(test, verify_client_landmark_test_checks(first, 3u));
    CHECK(test, verify_client_bench_landmark_wanted(&landmark_test_bench, 1u, 1u, first));
    verify_client_landmark_test_expect_old_path(test);
    CHECK(test, verify_client_landmark_test_playbook(first, 3u, 1u));
    CHECK(test, verify_client_landmark_test_ask(0u, WORK_QID_SESSION_ALIVE));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_FRAMECHECK_WANTED), 1u);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&landmark_test_bench, WORK_OUTCALL_WANT), 0u);
}

static void t_verify_client_landmark_replay_gives_same_state(ctest_t *test) {
    uint32_t outputs_before;
    CHECK(test, verify_client_landmark_test_ready(verify_client_bench_scripted_codec(), landmark_test_hash_a, 1u));
    CHECK(test, verify_client_landmark_test_ask(7u, WORK_QID_SESSION_ALIVE));
    CHECK(test, verify_client_bench_framecheck_done(&landmark_test_bench, 1u, FRAMECHECK_MATCH));
    memcpy(&landmark_test_saved, verify_client_bench_state(&landmark_test_bench), sizeof landmark_test_saved);
    outputs_before = verify_client_bench_output_count(&landmark_test_bench);
    CHECK(test, verify_client_bench_refold(&landmark_test_bench));
    CHECK_EQ_MEM(test, verify_client_bench_state(&landmark_test_bench), sizeof landmark_test_saved,
                 &landmark_test_saved, sizeof landmark_test_saved);
    CHECK_EQ_U64(test, verify_client_bench_output_count(&landmark_test_bench), outputs_before);
}

static void t_verify_client_landmark_old_log_replays_byte_identically(ctest_t *test) {
    const char body[] = "in=9 out=4 refused=0\n{\"answer\":\"yes\"}";
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request_blobs fixed;
    uint32_t outputs_before;
    CHECK(test, verify_client_landmark_test_open(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_landmark_test_ask(0u, WORK_QID_SESSION_ALIVE));
    CHECK(test, verify_client_bench_tick(&landmark_test_bench, 0u));
    CHECK(test, verify_client_bench_find_last(&landmark_test_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload));
    if (payload == NULL) return;
    memcpy(&fixed, payload, sizeof fixed);
    CHECK(test, verify_client_landmark_test_send_answer(fixed.go_seq, body));
    memcpy(&landmark_test_saved, verify_client_bench_state(&landmark_test_bench), sizeof landmark_test_saved);
    outputs_before = verify_client_bench_output_count(&landmark_test_bench);
    CHECK(test, verify_client_bench_refold(&landmark_test_bench));
    CHECK_EQ_MEM(test, verify_client_bench_state(&landmark_test_bench), sizeof landmark_test_saved,
                 &landmark_test_saved, sizeof landmark_test_saved);
    CHECK_EQ_U64(test, verify_client_bench_output_count(&landmark_test_bench), outputs_before);
}

static uint8_t verify_client_landmark_test_judge(const uint8_t hash[WORK_HASH_BYTES]) {
    return verify_client_landmark_judge(verify_client_bench_state(&landmark_test_bench), hash);
}

static void t_verify_client_landmark_judge_says_who_answers(ctest_t *test) {
    CHECK(test, verify_client_landmark_test_open(NULL));
    CHECK_EQ_U64(test, verify_client_landmark_test_judge(landmark_test_hash_a), 0);
    CHECK(test, verify_client_landmark_test_playbook(landmark_test_hash_a, 3u, 0u));
    CHECK_EQ_U64(test, verify_client_landmark_test_judge(landmark_test_hash_a), 0);
    CHECK(test, verify_client_landmark_test_playbook(landmark_test_hash_a, 3u, 1u));
    CHECK_EQ_U64(test, verify_client_landmark_test_judge(landmark_test_hash_a), 1);
    CHECK(test, verify_client_landmark_test_checks(landmark_test_hash_a, 2u));
    CHECK_EQ_U64(test, verify_client_landmark_test_judge(landmark_test_hash_a), 1);
    CHECK(test, verify_client_landmark_test_checks(landmark_test_hash_a, 3u));
    CHECK_EQ_U64(test, verify_client_landmark_test_judge(landmark_test_hash_a), 2);
    CHECK_EQ_U64(test, verify_client_landmark_test_judge(landmark_test_hash_b), 0);
    CHECK(test, verify_client_landmark_test_playbook(landmark_test_hash_b, 3u, 2u));
    CHECK_EQ_U64(test, verify_client_landmark_test_judge(landmark_test_hash_b), 1);
    CHECK_EQ_U64(test, verify_client_landmark_judge(NULL, landmark_test_hash_a), 0);
}

CTEST_SUITE("verify_client_landmark",
            {"verify_client_landmark_judge_says_who_answers", t_verify_client_landmark_judge_says_who_answers},
            {"verify_client_landmark_hash_match_passes_without_outside_call",
             t_verify_client_landmark_hash_match_passes_without_outside_call},
            {"verify_client_landmark_flag_and_question_find_step",
             t_verify_client_landmark_flag_and_question_find_step},
            {"verify_client_landmark_undecided_picture_asks_the_model",
             t_verify_client_landmark_undecided_picture_asks_the_model},
            {"verify_client_landmark_refused_picture_never_asks_the_model",
             t_verify_client_landmark_refused_picture_never_asks_the_model},
            {"verify_client_landmark_refusal_outlives_a_second_check",
             t_verify_client_landmark_refusal_outlives_a_second_check},
            {"verify_client_landmark_miss_without_model_question_answers_no",
             t_verify_client_landmark_miss_without_model_question_answers_no},
            {"verify_client_landmark_other_playbook_hash_uses_old_path",
             t_verify_client_landmark_other_playbook_hash_uses_old_path},
            {"verify_client_landmark_check_end_events_clear_request",
             t_verify_client_landmark_check_end_events_clear_request},
            {"verify_client_landmark_timeout_ticks_clear_request",
             t_verify_client_landmark_timeout_ticks_clear_request},
            {"verify_client_landmark_playbook_table_is_bounded",
             t_verify_client_landmark_playbook_table_is_bounded},
            {"verify_client_landmark_replay_gives_same_state",
             t_verify_client_landmark_replay_gives_same_state},
            {"verify_client_landmark_old_log_replays_byte_identically",
             t_verify_client_landmark_old_log_replays_byte_identically})
