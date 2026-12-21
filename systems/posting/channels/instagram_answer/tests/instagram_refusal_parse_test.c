#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram_answer/instagram_answer.h"

typedef struct instagram_refusal_status_box {
    uint64_t lead;
    instagram_status_verdict value;
    unsigned char tail[16];
} instagram_refusal_status_box;

typedef struct instagram_refusal_result_box {
    uint64_t lead;
    instagram_parse_outcome value;
    unsigned char tail[16];
} instagram_refusal_result_box;

static instagram_parse_work instagram_refusal_work;
static instagram_refusal_status_box instagram_refusal_status_slot;
static instagram_refusal_result_box instagram_refusal_result_slot;
static instagram_call_record instagram_refusal_record_slot;
static instagram_graph_error instagram_refusal_error_slot;
static const char instagram_refusal_zeroes[64] = {0};
static const unsigned char instagram_refusal_parse_tail[16] = "guard-tail-0001";

static void instagram_refusal_status_begin(void) {
    memset(&instagram_refusal_status_slot, 0, sizeof instagram_refusal_status_slot);
    instagram_refusal_status_slot.lead = 0x1111222233334444ULL;
    memcpy(instagram_refusal_status_slot.tail, instagram_refusal_parse_tail, sizeof instagram_refusal_status_slot.tail);
}

static void instagram_refusal_status_guard(ctest_t *test) {
    CHECK_EQ_U64(test, instagram_refusal_status_slot.lead, 0x1111222233334444ULL);
    CHECK_EQ_MEM(test, instagram_refusal_status_slot.tail, sizeof instagram_refusal_status_slot.tail,
                 instagram_refusal_parse_tail, 16);
}

static void instagram_refusal_result_begin(void) {
    memset(&instagram_refusal_result_slot, 0, sizeof instagram_refusal_result_slot);
    instagram_refusal_result_slot.lead = 0x9999AAAABBBBCCCCULL;
    memcpy(instagram_refusal_result_slot.tail, instagram_refusal_parse_tail, sizeof instagram_refusal_result_slot.tail);
}

static void instagram_refusal_result_guard(ctest_t *test) {
    CHECK_EQ_U64(test, instagram_refusal_result_slot.lead, 0x9999AAAABBBBCCCCULL);
    CHECK_EQ_MEM(test, instagram_refusal_result_slot.tail, sizeof instagram_refusal_result_slot.tail,
                 instagram_refusal_parse_tail, 16);
}

static bool instagram_refusal_id_call(core_str_t body) {
    instagram_refusal_status_begin();
    return instagram_parse_id_body(body, 36, &instagram_refusal_work, &instagram_refusal_status_slot.value);
}

static bool instagram_refusal_status_call(core_str_t body) {
    instagram_refusal_status_begin();
    return instagram_parse_status_body(body, &instagram_refusal_work, &instagram_refusal_status_slot.value);
}

static void instagram_refusal_record_set(uint16_t operation, uint8_t step, const char *ref) {
    size_t length = ref != NULL ? strlen(ref) : 0;
    memset(&instagram_refusal_record_slot, 0, sizeof instagram_refusal_record_slot);
    instagram_refusal_record_slot.operation = operation;
    instagram_refusal_record_slot.step = step;
    if (length > 0 && length <= INSTAGRAM_CONTAINER_ID_MAX) {
        memcpy(instagram_refusal_record_slot.ref, ref, length);
        instagram_refusal_record_slot.ref_bytes = posting_media_to_u8(length);
    }
}

static void t_refuse_call_quota_wrong_step(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "quota");
    CHECK(test, !instagram_call_is_quota(&instagram_refusal_record_slot));
}

static void t_refuse_call_quota_wrong_ref_bytes(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_CHECK, CHANNELS_STEP_SINGLE, "");
    CHECK(test, !instagram_call_is_quota(&instagram_refusal_record_slot));
}

static void t_refuse_iso_utc_empty_and_null(ctest_t *test) {
    int64_t utc = 17;
    CHECK(test, !instagram_parse_iso_utc((core_str_t){NULL, 0}, &utc));
    CHECK(test, !instagram_parse_iso_utc(core_str_from_cstr(""), &utc));
    CHECK(test, !instagram_parse_iso_utc(core_str_from_cstr("2026-01-31T20:00:00Z"), NULL));
    CHECK_EQ_I64(test, utc, 17);
}

static void t_refuse_id_body_empty(ctest_t *test) {
    CHECK(test, !instagram_refusal_id_call(core_str_from_cstr("")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_id_body_null_pointer(ctest_t *test) {
    CHECK(test, !instagram_refusal_id_call((core_str_t){NULL, 4}));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_id_body_null_work(ctest_t *test) {
    instagram_refusal_status_begin();
    CHECK(test, !instagram_parse_id_body(core_str_from_cstr("{\"id\":\"a\"}"), 36, NULL,
                                         &instagram_refusal_status_slot.value));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_id_body_loop_error(ctest_t *test) {
    CHECK(test, !instagram_refusal_id_call(core_str_from_cstr("{\"id\":}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_id_body_duplicate_id(ctest_t *test) {
    CHECK(test, !instagram_refusal_id_call(core_str_from_cstr("{\"id\":\"a\",\"id\":\"b\"}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.id_bytes, 1);
    CHECK_EQ_MEM(test, instagram_refusal_status_slot.value.remote_id, 1, "a", 1);
    CHECK_EQ_MEM(test, instagram_refusal_status_slot.value.remote_id + 1, 35, instagram_refusal_zeroes, 35);
    instagram_refusal_status_guard(test);
}

static void t_refuse_id_body_wrong_value_type(ctest_t *test) {
    CHECK(test, !instagram_refusal_id_call(core_str_from_cstr("{\"id\":5}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.id_bytes, 0);
    instagram_refusal_status_guard(test);
}

static void t_refuse_id_body_open_object(ctest_t *test) {
    CHECK(test, !instagram_refusal_id_call(core_str_from_cstr("{\"id\":{}}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.id_bytes, 0);
    instagram_refusal_status_guard(test);
}

static void t_refuse_id_body_error_key(ctest_t *test) {
    CHECK(test, !instagram_refusal_id_call(core_str_from_cstr("{\"error\":{}}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.has_error, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_empty(ctest_t *test) {
    CHECK(test, !instagram_refusal_status_call(core_str_from_cstr("")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_null_pointer(ctest_t *test) {
    CHECK(test, !instagram_refusal_status_call((core_str_t){NULL, 4}));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_null_work(ctest_t *test) {
    instagram_refusal_status_begin();
    CHECK(test, !instagram_parse_status_body(core_str_from_cstr("{\"status_code\":\"FINISHED\"}"), NULL,
                                             &instagram_refusal_status_slot.value));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_loop_error(ctest_t *test) {
    CHECK(test, !instagram_refusal_status_call(core_str_from_cstr("{\"status_code\":}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_duplicate_id(ctest_t *test) {
    CHECK(test, !instagram_refusal_status_call(
        core_str_from_cstr("{\"status_code\":\"FINISHED\",\"id\":\"a\",\"id\":\"b\"}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.id_bytes, 1);
    CHECK_EQ_MEM(test, instagram_refusal_status_slot.value.remote_id + 1, 35, instagram_refusal_zeroes, 35);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_duplicate_status(ctest_t *test) {
    CHECK(test, !instagram_refusal_status_call(
        core_str_from_cstr("{\"status_code\":\"FINISHED\",\"status_code\":\"ERROR\"}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_invalid_id(ctest_t *test) {
    CHECK(test, !instagram_refusal_status_call(
        core_str_from_cstr("{\"status_code\":\"FINISHED\",\"id\":\"bad/id\"}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.id_bytes, 0);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_id_over_max(ctest_t *test) {
    CHECK(test, !instagram_refusal_status_call(core_str_from_cstr(
        "{\"status_code\":\"FINISHED\",\"id\":\"0123456789012345678901234567890123456\"}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.id_bytes, 0);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_wrong_status_type(ctest_t *test) {
    CHECK(test, !instagram_refusal_status_call(core_str_from_cstr("{\"status_code\":5}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_wrong_id_type(ctest_t *test) {
    CHECK(test, !instagram_refusal_status_call(
        core_str_from_cstr("{\"status_code\":\"FINISHED\",\"id\":5}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.state, INSTAGRAM_STATUS_FINISHED);
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.id_bytes, 0);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_open_object(ctest_t *test) {
    CHECK(test, !instagram_refusal_status_call(core_str_from_cstr("{\"status_code\":{}}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_status_body_error_key(ctest_t *test) {
    CHECK(test, !instagram_refusal_status_call(core_str_from_cstr("{\"error\":{}}")));
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.malformed, 0);
    CHECK_EQ_U64(test, instagram_refusal_status_slot.value.has_error, 1);
    instagram_refusal_status_guard(test);
}

static void t_refuse_classify_invalid_object(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    memset(&instagram_refusal_error_slot, 0, sizeof instagram_refusal_error_slot);
    instagram_refusal_error_slot.valid_object = false;
    instagram_refusal_error_slot.has_code = true;
    instagram_refusal_error_slot.code = 100;
    instagram_refusal_result_begin();
    instagram_classify_graph_error(&instagram_refusal_record_slot, &instagram_refusal_error_slot, 400,
                                   &instagram_refusal_result_slot.value);
    CHECK_EQ_U64(test, instagram_refusal_result_slot.value.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    instagram_refusal_result_guard(test);
}

static void t_refuse_classify_status_429_rate_limit(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    memset(&instagram_refusal_error_slot, 0, sizeof instagram_refusal_error_slot);
    instagram_refusal_error_slot.valid_object = true;
    instagram_refusal_error_slot.has_code = true;
    instagram_refusal_error_slot.code = 777;
    instagram_refusal_result_begin();
    instagram_classify_graph_error(&instagram_refusal_record_slot, &instagram_refusal_error_slot, 429,
                                   &instagram_refusal_result_slot.value);
    CHECK_EQ_U64(test, instagram_refusal_result_slot.value.result.outcome, OUTCALL_OUTCOME_LIMITED);
    instagram_refusal_result_guard(test);
}

static void t_refuse_classify_status_599_unknown(ctest_t *test) {
    instagram_refusal_record_set(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    memset(&instagram_refusal_error_slot, 0, sizeof instagram_refusal_error_slot);
    instagram_refusal_error_slot.valid_object = true;
    instagram_refusal_error_slot.has_code = true;
    instagram_refusal_error_slot.code = 777;
    instagram_refusal_result_begin();
    instagram_classify_graph_error(&instagram_refusal_record_slot, &instagram_refusal_error_slot, 599,
                                   &instagram_refusal_result_slot.value);
    CHECK_EQ_U64(test, instagram_refusal_result_slot.value.result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    instagram_refusal_result_guard(test);
}

CTEST_SUITE("instagram_refusal_parse",
            {"refuse_call_quota_wrong_step", t_refuse_call_quota_wrong_step},
            {"refuse_call_quota_wrong_ref_bytes", t_refuse_call_quota_wrong_ref_bytes},
            {"refuse_iso_utc_empty_and_null", t_refuse_iso_utc_empty_and_null},
            {"refuse_id_body_empty", t_refuse_id_body_empty},
            {"refuse_id_body_null_pointer", t_refuse_id_body_null_pointer},
            {"refuse_id_body_null_work", t_refuse_id_body_null_work},
            {"refuse_id_body_loop_error", t_refuse_id_body_loop_error},
            {"refuse_id_body_duplicate_id", t_refuse_id_body_duplicate_id},
            {"refuse_id_body_wrong_value_type", t_refuse_id_body_wrong_value_type},
            {"refuse_id_body_open_object", t_refuse_id_body_open_object},
            {"refuse_id_body_error_key", t_refuse_id_body_error_key},
            {"refuse_status_body_empty", t_refuse_status_body_empty},
            {"refuse_status_body_null_pointer", t_refuse_status_body_null_pointer},
            {"refuse_status_body_null_work", t_refuse_status_body_null_work},
            {"refuse_status_body_loop_error", t_refuse_status_body_loop_error},
            {"refuse_status_body_duplicate_id", t_refuse_status_body_duplicate_id},
            {"refuse_status_body_duplicate_status", t_refuse_status_body_duplicate_status},
            {"refuse_status_body_invalid_id", t_refuse_status_body_invalid_id},
            {"refuse_status_body_id_over_max", t_refuse_status_body_id_over_max},
            {"refuse_status_body_wrong_status_type", t_refuse_status_body_wrong_status_type},
            {"refuse_status_body_wrong_id_type", t_refuse_status_body_wrong_id_type},
            {"refuse_status_body_open_object", t_refuse_status_body_open_object},
            {"refuse_status_body_error_key", t_refuse_status_body_error_key},
            {"refuse_classify_invalid_object", t_refuse_classify_invalid_object},
            {"refuse_classify_status_429_rate_limit", t_refuse_classify_status_429_rate_limit},
            {"refuse_classify_status_599_unknown", t_refuse_classify_status_599_unknown})
