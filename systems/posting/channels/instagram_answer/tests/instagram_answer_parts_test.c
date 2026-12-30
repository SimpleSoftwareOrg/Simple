#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram_answer/instagram_answer.h"

static instagram_parse_work instagram_answer_parts_work;
static instagram_parse_outcome instagram_answer_parts_outcome;
static instagram_graph_error instagram_answer_parts_error;
static instagram_list_verdict instagram_answer_parts_verdict;
static instagram_call_record instagram_answer_parts_record_room;
static instagram_parse_input instagram_answer_parts_input;
static outcall_answered instagram_answer_parts_event;
static channels_done_arg instagram_answer_parts_done_room;

static void instagram_answer_parts_record(uint16_t operation, uint8_t step, const char *ref) {
    size_t length = ref != NULL ? strlen(ref) : 0;
    memset(&instagram_answer_parts_record_room, 0, sizeof instagram_answer_parts_record_room);
    instagram_answer_parts_record_room.go_seq = 9;
    instagram_answer_parts_record_room.operation = operation;
    instagram_answer_parts_record_room.step = step;
    if (length > 0 && length <= INSTAGRAM_CONTAINER_ID_MAX) {
        memcpy(instagram_answer_parts_record_room.ref, ref, length);
        instagram_answer_parts_record_room.ref_bytes = posting_media_to_u8(length);
    }
}

static instagram_check_target instagram_answer_parts_target(int64_t start_utc, const char *prefix, size_t length) {
    instagram_check_target target;
    memset(&target, 0, sizeof target);
    target.has_target = 1;
    target.start_utc = start_utc;
    if (prefix != NULL && length <= INSTAGRAM_CHECK_PREFIX_BYTES) {
        memcpy(target.prefix, prefix, length);
        target.prefix_bytes = posting_media_to_u8(length);
    }
    return target;
}

static const channels_done_arg *instagram_answer_parts_done(const instagram_parse_outcome *outcome) {
    memcpy(&instagram_answer_parts_done_room, outcome->result.done_arg, sizeof instagram_answer_parts_done_room);
    return &instagram_answer_parts_done_room;
}

static void t_instagram_answer_container_id_valid_bounds(ctest_t *test) {
    CHECK(test, instagram_container_id_valid(core_str_from_cstr("ctr_AB-12"), 36));
    CHECK(test, instagram_container_id_valid(core_str_from_cstr("1234567890123456789012345678901"), 31));
    CHECK(test, !instagram_container_id_valid(core_str_from_cstr("12345678901234567890123456789012"), 31));
    CHECK(test, !instagram_container_id_valid(core_str_from_cstr("bad/id"), 31));
    CHECK(test, !instagram_container_id_valid(core_str_from_cstr(""), 31));
    CHECK(test, !instagram_container_id_valid((core_str_t){NULL, 0}, 31));
}

static void t_instagram_answer_call_is_quota_matches_only_quota(ctest_t *test) {
    instagram_answer_parts_record(CHANNELS_OP_CHECK, CHANNELS_STEP_SINGLE, "quota");
    CHECK(test, instagram_call_is_quota(&instagram_answer_parts_record_room));
    instagram_answer_parts_record(CHANNELS_OP_CHECK, CHANNELS_STEP_SINGLE, "quotb");
    CHECK(test, !instagram_call_is_quota(&instagram_answer_parts_record_room));
    instagram_answer_parts_record(CHANNELS_OP_SEND, CHANNELS_STEP_SINGLE, "quota");
    CHECK(test, !instagram_call_is_quota(&instagram_answer_parts_record_room));
    CHECK(test, !instagram_call_is_quota(NULL));
}

static void t_instagram_answer_parse_id_body_valid_and_bad(ctest_t *test) {
    instagram_status_verdict verdict;
    CHECK(test, instagram_parse_id_body(core_str_from_cstr("{\"id\":\"med_77\"}"), 36,
                                        &instagram_answer_parts_work, &verdict));
    CHECK_EQ_U64(test, verdict.id_bytes, 6);
    CHECK_EQ_MEM(test, verdict.remote_id, verdict.id_bytes, "med_77", 6);
    CHECK(test, !instagram_parse_id_body(core_str_from_cstr("{\"id\":\"bad/id\"}"), 36,
                                         &instagram_answer_parts_work, &verdict));
    CHECK(test, !instagram_parse_id_body(core_str_from_cstr("{}"), 36, &instagram_answer_parts_work, &verdict));
}

static void t_instagram_answer_parse_status_body_valid_and_bad(ctest_t *test) {
    instagram_status_verdict verdict;
    CHECK(test, instagram_parse_status_body(core_str_from_cstr("{\"status_code\":\"FINISHED\",\"id\":\"ctr_55\"}"),
                                            &instagram_answer_parts_work, &verdict));
    CHECK_EQ_U64(test, verdict.state, INSTAGRAM_STATUS_FINISHED);
    CHECK_EQ_U64(test, verdict.id_bytes, 6);
    CHECK(test, !instagram_parse_status_body(core_str_from_cstr("{\"status_code\":\"WEIRD\"}"),
                                             &instagram_answer_parts_work, &verdict));
    CHECK(test, !instagram_parse_status_body(core_str_from_cstr("{}"), &instagram_answer_parts_work, &verdict));
}

static void t_instagram_answer_parse_graph_error_fields(ctest_t *test) {
    static const char body[] = "{\"error\":{\"message\":\"Bad\\nline\",\"code\":100,\"error_subcode\":2207042}}";
    CHECK(test, instagram_parse_graph_error(core_str_from_cstr(body), &instagram_answer_parts_work,
                                            &instagram_answer_parts_error));
    CHECK_EQ_U64(test, instagram_answer_parts_error.code, 100);
    CHECK_EQ_U64(test, instagram_answer_parts_error.subcode, 2207042);
    CHECK_EQ_U64(test, instagram_answer_parts_error.msg_bytes, 8);
    CHECK_EQ_MEM(test, instagram_answer_parts_error.message, instagram_answer_parts_error.msg_bytes, "Bad\nline", 8);
    CHECK(test, instagram_parse_graph_error(core_str_from_cstr("{\"error\":{}}"), &instagram_answer_parts_work,
                                            &instagram_answer_parts_error));
    CHECK_EQ_U64(test, instagram_answer_parts_error.valid_object, 1);
    CHECK(test, !instagram_parse_graph_error(core_str_from_cstr("not-json"), &instagram_answer_parts_work,
                                             &instagram_answer_parts_error));
    CHECK_EQ_U64(test, instagram_answer_parts_error.malformed, 1);
}

static void t_instagram_answer_classify_graph_error_auth_and_limits(ctest_t *test) {
    instagram_answer_parts_record(CHANNELS_OP_CHECK, CHANNELS_STEP_SINGLE, "quota");
    memset(&instagram_answer_parts_outcome, 0, sizeof instagram_answer_parts_outcome);
    instagram_answer_parts_error = (instagram_graph_error){.valid_object = true, .has_code = true, .code = 190};
    instagram_classify_graph_error(&instagram_answer_parts_record_room, &instagram_answer_parts_error, 400,
                                   &instagram_answer_parts_outcome);
    CHECK_EQ_U64(test, instagram_answer_parts_outcome.result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, instagram_answer_parts_done(&instagram_answer_parts_outcome)->error_code, 190);
    CHECK_EQ_U64(test, instagram_answer_parts_done(&instagram_answer_parts_outcome)->flags,
                 CHANNELS_DONE_FLAG_EXCHANGED);
    memset(&instagram_answer_parts_outcome, 0, sizeof instagram_answer_parts_outcome);
    instagram_answer_parts_error = (instagram_graph_error){.valid_object = true, .has_code = true, .code = 9,
                                                           .has_subcode = true, .subcode = 2207042};
    instagram_classify_graph_error(&instagram_answer_parts_record_room, &instagram_answer_parts_error, 400,
                                   &instagram_answer_parts_outcome);
    CHECK_EQ_U64(test, instagram_answer_parts_outcome.result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, instagram_answer_parts_outcome.error_subcode, 2207042);
}

static void t_instagram_answer_classify_graph_error_refusal_and_malformed(ctest_t *test) {
    instagram_answer_parts_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    memset(&instagram_answer_parts_outcome, 0, sizeof instagram_answer_parts_outcome);
    instagram_answer_parts_error = (instagram_graph_error){.valid_object = true, .has_code = true, .code = 100,
                                                           .msg_bytes = 7};
    memcpy(instagram_answer_parts_error.message, "expired", 7);
    instagram_classify_graph_error(&instagram_answer_parts_record_room, &instagram_answer_parts_error, 400,
                                   &instagram_answer_parts_outcome);
    CHECK_EQ_U64(test, instagram_answer_parts_outcome.result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, instagram_answer_parts_done(&instagram_answer_parts_outcome)->error_code, 100);
    CHECK_EQ_U64(test, instagram_answer_parts_outcome.refusal_bytes, 7);
    CHECK_EQ_MEM(test, instagram_answer_parts_outcome.refusal_text,
                 instagram_answer_parts_outcome.refusal_bytes, "expired", 7);
    instagram_answer_parts_error.malformed = true;
    memset(&instagram_answer_parts_outcome, 0, sizeof instagram_answer_parts_outcome);
    instagram_classify_graph_error(&instagram_answer_parts_record_room, &instagram_answer_parts_error, 400,
                                   &instagram_answer_parts_outcome);
    CHECK_EQ_U64(test, instagram_answer_parts_outcome.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_instagram_answer_parse_list_body_verdicts(ctest_t *test) {
    static const char match_body[] =
        "{\"data\":[{\"id\":\"med_1\",\"caption\":\"Wanted\","
        "\"timestamp\":\"2026-01-31T20:00:00+0000\",\"permalink\":\"https://example.invalid/p/1\"}]}";
    static instagram_check_target target;
    target = instagram_answer_parts_target(1769889600, "Wanted", 6);
    instagram_parse_list_body(core_str_from_cstr(match_body), &target, &instagram_answer_parts_work,
                              &instagram_answer_parts_verdict);
    CHECK_EQ_U64(test, instagram_answer_parts_verdict.malformed, 0);
    CHECK_EQ_U64(test, instagram_answer_parts_verdict.verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, instagram_answer_parts_verdict.remote_bytes, 5);
    CHECK_EQ_MEM(test, instagram_answer_parts_verdict.remote_id, instagram_answer_parts_verdict.remote_bytes,
                 "med_1", 5);
    CHECK_EQ_U64(test, instagram_answer_parts_verdict.permalink_bytes, 27);
    CHECK_EQ_MEM(test, instagram_answer_parts_verdict.permalink, instagram_answer_parts_verdict.permalink_bytes,
                 "https://example.invalid/p/1", 27);
    instagram_parse_list_body(core_str_from_cstr("{\"data\":[]}"), &target, &instagram_answer_parts_work,
                              &instagram_answer_parts_verdict);
    CHECK_EQ_U64(test, instagram_answer_parts_verdict.verdict, CHANNELS_CHECK_ABSENT);
    instagram_parse_list_body(core_str_from_cstr("{\"data\":[]}"), NULL, &instagram_answer_parts_work,
                              &instagram_answer_parts_verdict);
    CHECK_EQ_U64(test, instagram_answer_parts_verdict.verdict, CHANNELS_CHECK_UNSURE);
    instagram_parse_list_body(core_str_from_cstr("{\"wrong\":[]}"), &target, &instagram_answer_parts_work,
                              &instagram_answer_parts_verdict);
    CHECK_EQ_U64(test, instagram_answer_parts_verdict.malformed, 1);
}

static void t_instagram_answer_parse_answer_without_scratch_is_bad(ctest_t *test) {
    instagram_answer_parts_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    memset(&instagram_answer_parts_event, 0, sizeof instagram_answer_parts_event);
    instagram_answer_parts_event.go_seq = 9;
    instagram_answer_parts_event.status = 200;
    instagram_answer_parts_event.outcome = INSTAGRAM_DRIVER_ANSWERED;
    instagram_answer_parts_event.exchanged = 1;
    memset(&instagram_answer_parts_input, 0, sizeof instagram_answer_parts_input);
    instagram_answer_parts_input.record = &instagram_answer_parts_record_room;
    instagram_answer_parts_input.event = &instagram_answer_parts_event;
    instagram_answer_parts_input.body = core_str_from_cstr("{\"id\":\"ctr_1\"}");
    memset(&instagram_answer_parts_outcome, 0, sizeof instagram_answer_parts_outcome);
    instagram_parse_answer(&instagram_answer_parts_input, &instagram_answer_parts_outcome);
    CHECK_EQ_U64(test, instagram_answer_parts_outcome.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    instagram_answer_parts_outcome.error_subcode = 77;
    instagram_parse_answer(NULL, &instagram_answer_parts_outcome);
    CHECK_EQ_U64(test, instagram_answer_parts_outcome.error_subcode, 77);
}

static void t_instagram_answer_limits_and_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, INSTAGRAM_PERMALINK_MAX, 512);
    CHECK_EQ_U64(test, INSTAGRAM_MEDIA_ID_MAX, 36);
    CHECK_EQ_U64(test, INSTAGRAM_CONTAINER_ID_MAX, 31);
    CHECK_EQ_U64(test, INSTAGRAM_CHECK_PREFIX_BYTES, 64);
    CHECK_EQ_U64(test, INSTAGRAM_CAROUSEL_MAX, 4);
    CHECK_EQ_U64(test, INSTAGRAM_PARSE_SCRATCH_BYTES, 20480);
    CHECK_EQ_U64(test, sizeof(instagram_call_record), 80);
    CHECK_EQ_U64(test, sizeof(instagram_check_target), 80);
    CHECK_EQ_U64(test, sizeof(instagram_parse_work) <= 20480, 1);
}

CTEST_SUITE("instagram_answer_parts",
            {"container_id_valid_bounds", t_instagram_answer_container_id_valid_bounds},
            {"call_is_quota_matches_only_quota", t_instagram_answer_call_is_quota_matches_only_quota},
            {"parse_id_body_valid_and_bad", t_instagram_answer_parse_id_body_valid_and_bad},
            {"parse_status_body_valid_and_bad", t_instagram_answer_parse_status_body_valid_and_bad},
            {"parse_graph_error_fields", t_instagram_answer_parse_graph_error_fields},
            {"classify_graph_error_auth_and_limits", t_instagram_answer_classify_graph_error_auth_and_limits},
            {"classify_graph_error_refusal_and_malformed",
             t_instagram_answer_classify_graph_error_refusal_and_malformed},
            {"parse_list_body_verdicts", t_instagram_answer_parse_list_body_verdicts},
            {"parse_answer_without_scratch_is_bad", t_instagram_answer_parse_answer_without_scratch_is_bad},
            {"limits_and_sizes_pinned", t_instagram_answer_limits_and_sizes_pinned})
