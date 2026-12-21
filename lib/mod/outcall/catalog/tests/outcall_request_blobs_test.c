#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { REQBLOBS_PAYLOAD_CAP = 65792 };

static unsigned char reqblobs_payload[REQBLOBS_PAYLOAD_CAP];

static uint32_t reqblobs_finish(const void *fixed, uint32_t fixed_bytes, uint32_t tail_bytes) {
    memset(reqblobs_payload, 0, sizeof reqblobs_payload);
    memcpy(reqblobs_payload, fixed, fixed_bytes);
    memset(reqblobs_payload + fixed_bytes, 'x', tail_bytes);
    return fixed_bytes + tail_bytes;
}

static outcall_request_blobs reqblobs_fixed(uint16_t method, uint16_t host, uint32_t body) {
    outcall_request_blobs fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.starts = 2;
    fixed.go_seq = 9;
    fixed.budget_ms = 5000;
    fixed.answer_max = 4096;
    fixed.method_bytes = method;
    fixed.host_bytes = host;
    fixed.body_bytes = body;
    return fixed;
}

static uint32_t reqblobs_build(const outcall_request_blobs *fixed) {
    uint32_t tail = (uint32_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes;
    tail += (uint32_t)fixed->auth_bytes + fixed->capture_bytes + fixed->body_bytes;
    return reqblobs_finish(fixed, sizeof *fixed, tail);
}

static outcall_answered_blobs reqblobs_answered_fixed(uint8_t outcome) {
    outcall_answered_blobs fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.go_seq = 9;
    fixed.status = 200;
    fixed.outcome = outcome;
    return fixed;
}

static evcat_validity reqblobs_verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, reqblobs_payload, length);
    return layout == EVCAT_VALID ? evcat_values(entry, reqblobs_payload, length) : layout;
}

static void t_request_blobs_sizes_and_bounds_fit_the_event_limit(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(outcall_request_blobs), 224);
    CHECK_EQ_U64(test, sizeof(outcall_answered_blobs), 104);
    CHECK_EQ_U64(test, OUTCALL_BLOB_PARTS_MAX, 4);
    CHECK_EQ_U64(test, OUTCALL_BLOB_ENC_JSON_STRING, 1);
    CHECK_EQ_U64(test, OUTCALL_BLOB_ENC_BASE64, 2);
    CHECK_EQ_U64(test, OUTCALL_BLOB_ENC_URLENCODED, 3);
    CHECK_EQ_U64(test, OUTCALL_BLOB_ENC_PATH_SEGMENT, 4);
    CHECK_EQ_U64(test, OUTCALL_BLOB_ENC_MAX, 4);
    CHECK_EQ_U64(test, OUTCALL_PATH_SEGMENT_MAX, 128);
    CHECK_EQ_U64(test, OUTCALL_BLOBS_OUTCOME_MAX, 10);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&outcall_request_blobs_entry), 65536);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&outcall_answered_blobs_entry), 65536);
    CHECK_EQ_I64(test, outcall_request_blobs_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, outcall_answered_blobs_entry.border, EV_EXTERNAL);
}

static void t_request_blobs_min_and_max_payloads_validate(ctest_t *test) {
    outcall_request_blobs fixed = reqblobs_fixed(1, 1, 0);
    uint32_t length = reqblobs_build(&fixed);
    CHECK_EQ_U64(test, length, 226);
    CHECK_EQ_I64(test, reqblobs_verdict(&outcall_request_blobs_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_blobs_entry, reqblobs_payload, 223), EVCAT_SHORT);
    fixed = reqblobs_fixed(16, 253, 65280 - 16 - 253);
    length = reqblobs_build(&fixed);
    CHECK_EQ_U64(test, length, 224 + 65280);
    CHECK_EQ_I64(test, reqblobs_verdict(&outcall_request_blobs_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_blobs_entry, reqblobs_payload, length + 1), EVCAT_LONG);
}

static void t_request_blobs_fields_and_reserved_are_bounded(ctest_t *test) {
    outcall_request_blobs fixed = reqblobs_fixed(4, 11, 8);
    fixed.blob_count = 4;
    fixed.blob_encoding[0] = 1;
    fixed.blob_encoding[1] = 2;
    fixed.blob_encoding[2] = 3;
    fixed.blob_encoding[3] = 0;
    fixed.blob_bytes[0] = 1048576;
    fixed.blob_place[0] = 65280;
    CHECK_EQ_I64(test, reqblobs_verdict(&outcall_request_blobs_entry, reqblobs_build(&fixed)), EVCAT_VALID);
    fixed.blob_count = 5;
    CHECK_EQ_I64(test, reqblobs_verdict(&outcall_request_blobs_entry, reqblobs_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed.blob_count = 1;
    fixed.blob_encoding[0] = 5;
    CHECK_EQ_I64(test, reqblobs_verdict(&outcall_request_blobs_entry, reqblobs_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed.blob_encoding[0] = 1;
    fixed.blob_bytes[0] = 1048577;
    CHECK_EQ_I64(test, reqblobs_verdict(&outcall_request_blobs_entry, reqblobs_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed.blob_bytes[0] = 1;
    fixed.blob_place[0] = 65281;
    CHECK_EQ_I64(test, reqblobs_verdict(&outcall_request_blobs_entry, reqblobs_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed.blob_place[0] = 0;
    fixed.reserved[0] = 1;
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_blobs_entry, reqblobs_payload, reqblobs_build(&fixed)), EVCAT_NOT_ZERO);
}

static void t_answered_blobs_accepts_outcome_ten_and_refuses_eleven(ctest_t *test) {
    outcall_answered_blobs fixed = reqblobs_answered_fixed(10);
    uint32_t length = reqblobs_finish(&fixed, sizeof fixed, 0);
    CHECK_EQ_U64(test, length, 104);
    CHECK_EQ_I64(test, reqblobs_verdict(&outcall_answered_blobs_entry, length), EVCAT_VALID);
    fixed.outcome = 11;
    length = reqblobs_finish(&fixed, sizeof fixed, 0);
    CHECK_EQ_I64(test, reqblobs_verdict(&outcall_answered_blobs_entry, length), EVCAT_OUT_OF_RANGE);
    fixed.outcome = 0;
    fixed.reserved[1] = 1;
    length = reqblobs_finish(&fixed, sizeof fixed, 0);
    CHECK_EQ_I64(test, evcat_layout(&outcall_answered_blobs_entry, reqblobs_payload, length), EVCAT_NOT_ZERO);
}

CTEST_SUITE("outcall_request_blobs",
            {"request_blobs_sizes_and_bounds_fit_the_event_limit", t_request_blobs_sizes_and_bounds_fit_the_event_limit},
            {"request_blobs_min_and_max_payloads_validate", t_request_blobs_min_and_max_payloads_validate},
            {"request_blobs_fields_and_reserved_are_bounded", t_request_blobs_fields_and_reserved_are_bounded},
            {"answered_blobs_accepts_outcome_ten_and_refuses_eleven", t_answered_blobs_accepts_outcome_ten_and_refuses_eleven})
