#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static instagram_parse_scratch scratch;
static instagram_parse_outcome outcome_buf;

static const instagram_parse_outcome *quota_parse_into(const char *body, uint16_t status,
                                                       instagram_parse_outcome *dest) {
    instagram_call_record rec = bench_make_record(CHANNELS_OP_CHECK, CHANNELS_STEP_SINGLE, "quota");
    outcall_answered event = bench_make_answered(11, status, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_parse_input input = {
        .record = &rec,
        .event = &event,
        .scratch = &scratch,
        .body = core_str_from_cstr(body),
    };
    instagram_parse_answer(&input, dest);
    return dest;
}

static channels_done_arg quota_done_of(const instagram_parse_outcome *outcome) {
    channels_done_arg done;
    memcpy(&done, outcome->result.done_arg, sizeof done);
    return done;
}

static void t_instagram_quota_answer_data_array(ctest_t *test) {
    const instagram_parse_outcome *out = quota_parse_into(
        "{\"data\":[{\"quota_usage\":7,\"config\":{\"quota_total\":100,\"quota_duration\":86400}}]}",
        200, &outcome_buf);
    CHECK_EQ_U64(test, out->result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, out->result.exchanged, 1);
    CHECK_EQ_U64(test, quota_done_of(out).expires_in_s, 100);
    CHECK_EQ_U64(test, quota_done_of(out).error_code, 7);
    CHECK_EQ_U64(test, quota_done_of(out).remote_id_bytes, 0);
    CHECK_EQ_U64(test, quota_done_of(out).check_verdict, 0);
}

static void t_instagram_quota_answer_root_object(ctest_t *test) {
    const instagram_parse_outcome *out = quota_parse_into(
        "{\"quota_usage\":5,\"config\":{\"quota_total\":50}}", 200, &outcome_buf);
    CHECK_EQ_U64(test, out->result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, quota_done_of(out).expires_in_s, 50);
    CHECK_EQ_U64(test, quota_done_of(out).error_code, 5);
}

static void t_instagram_quota_answer_malformed(ctest_t *test) {
    CHECK_EQ_U64(test, quota_parse_into("{\"data\":[{\"quota_usage\":7}]}", 200, &outcome_buf)->result.outcome,
                 OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, quota_parse_into("{\"data\":[]}", 200, &outcome_buf)->result.outcome,
                 OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, quota_parse_into("{\"data\":[{\"quota_usage\":-1,\"config\":{\"quota_total\":10}}]}",
                                        200, &outcome_buf)->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, quota_parse_into("not-json", 200, &outcome_buf)->result.outcome,
                 OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_instagram_quota_answer_graph_error(ctest_t *test) {
    const instagram_parse_outcome *out = quota_parse_into(
        "{\"error\":{\"message\":\"token expired\",\"code\":190}}", 400, &outcome_buf);
    CHECK_EQ_U64(test, out->result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, quota_done_of(out).error_code, 190);
    CHECK_EQ_U64(test, quota_done_of(out).expires_in_s, 0);
}

static void t_instagram_media_count_rides_on_container_answers(ctest_t *test) {
    instagram_call_record send = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered event = bench_make_answered(11, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    instagram_parse_input input = {
        .record = &send,
        .event = &event,
        .scratch = &scratch,
        .media_count = 3,
        .body = core_str_from_cstr("{\"id\":\"ctr_3\"}"),
    };
    instagram_call_record status = bench_make_record(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_3");
    instagram_parse_input check_input = {
        .record = &status,
        .event = &event,
        .scratch = &scratch,
        .media_count = 3,
        .body = core_str_from_cstr("{\"status_code\":\"FINISHED\"}"),
    };
    instagram_parse_answer(&input, &outcome_buf);
    CHECK_EQ_U64(test, quota_done_of(&outcome_buf).expires_in_s, 3);
    CHECK_EQ_U64(test, quota_done_of(&outcome_buf).remote_id_bytes, 5);
    instagram_parse_answer(&check_input, &outcome_buf);
    CHECK_EQ_U64(test, quota_done_of(&outcome_buf).check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, quota_done_of(&outcome_buf).expires_in_s, 3);
}

CTEST_SUITE("instagram_quota",
            {"quota_answer_data_array", t_instagram_quota_answer_data_array},
            {"quota_answer_root_object", t_instagram_quota_answer_root_object},
            {"quota_answer_malformed", t_instagram_quota_answer_malformed},
            {"quota_answer_graph_error", t_instagram_quota_answer_graph_error},
            {"media_count_rides_on_container_answers",
             t_instagram_media_count_rides_on_container_answers})
