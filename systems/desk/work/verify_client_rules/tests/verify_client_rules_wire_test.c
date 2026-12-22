#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify_client_rules/verify_client_rules.h"

typedef struct verify_client_rules_test_blob_store {
    const unsigned char *window;
    uint32_t bytes;
    bool missing;
} verify_client_rules_test_blob_store;

static const unsigned char *verify_client_rules_test_blob(const ev_view *view, const unsigned char *hash,
                                                          uint32_t *bytes) {
    const verify_client_rules_test_blob_store *store = view->host;
    (void)hash;
    if (store->missing) return NULL;
    *bytes = store->bytes;
    return store->window;
}

static ev_view verify_client_rules_test_view(verify_client_rules_test_blob_store *store,
                                             const unsigned char *tail, uint32_t tail_bytes) {
    ev_view view;
    memset(&view, 0, sizeof view);
    view.host = store;
    view.blob = verify_client_rules_test_blob;
    view.tail = tail;
    view.tail_bytes = tail_bytes;
    return view;
}

static void t_verify_client_rules_blob_bytes(ctest_t *test) {
    const unsigned char window[4] = {1u, 2u, 3u, 4u};
    verify_client_rules_test_blob_store store = {.window = window, .bytes = 4u, .missing = false};
    ev_view view = verify_client_rules_test_view(&store, NULL, 0u);
    uint8_t hash[WORK_HASH_BYTES] = {0};
    uint32_t bytes = 99u;
    CHECK(test, verify_client_rules_blob_bytes(&view, hash, &bytes));
    CHECK_EQ_U64(test, bytes, 4);
    store.missing = true;
    bytes = 77u;
    CHECK(test, !verify_client_rules_blob_bytes(&view, hash, &bytes));
    CHECK_EQ_U64(test, bytes, 77);
    view.blob = NULL;
    CHECK(test, !verify_client_rules_blob_bytes(&view, hash, &bytes));
    CHECK_EQ_U64(test, bytes, 77);
}

static void t_verify_client_rules_frame_blob_bytes(ctest_t *test) {
    const unsigned char window[4] = {5u, 6u, 7u, 8u};
    verify_client_rules_test_blob_store store = {.window = window, .bytes = 6u, .missing = false};
    ev_view view = verify_client_rules_test_view(&store, NULL, 0u);
    uint8_t hash[WORK_HASH_BYTES] = {0};
    uint32_t bytes = 0u;
    CHECK(test, verify_client_rules_frame_blob_bytes(&view, hash, 6u, &bytes));
    CHECK_EQ_U64(test, bytes, 6);
    CHECK(test, !verify_client_rules_frame_blob_bytes(&view, hash, 5u, &bytes));
    store.bytes = 0u;
    CHECK(test, !verify_client_rules_frame_blob_bytes(&view, hash, 10u, &bytes));
    store.missing = true;
    store.bytes = 2u;
    CHECK(test, !verify_client_rules_frame_blob_bytes(&view, hash, 10u, &bytes));
}

static void t_verify_client_rules_field_blob_bytes(ctest_t *test) {
    const unsigned char window[4] = {9u, 10u, 11u, 12u};
    verify_client_rules_test_blob_store store = {.window = window, .bytes = 0u, .missing = false};
    ev_view view = verify_client_rules_test_view(&store, NULL, 0u);
    uint8_t hash[WORK_HASH_BYTES] = {0};
    uint32_t bytes = 9u;
    CHECK(test, verify_client_rules_field_blob_bytes(&view, hash, 8u, &bytes));
    CHECK_EQ_U64(test, bytes, 0);
    store.bytes = 8u;
    CHECK(test, verify_client_rules_field_blob_bytes(&view, hash, 8u, &bytes));
    CHECK_EQ_U64(test, bytes, 8);
    CHECK(test, !verify_client_rules_field_blob_bytes(&view, hash, 7u, &bytes));
    store.bytes = 9u;
    CHECK(test, !verify_client_rules_field_blob_bytes(&view, hash, 8u, &bytes));
}

static void verify_client_rules_test_valid_blobs(outcall_request_blobs *fixed) {
    memset(fixed, 0, sizeof *fixed);
    fixed->method_bytes = 1u;
    fixed->host_bytes = 2u;
    fixed->path_bytes = 3u;
    fixed->type_bytes = 4u;
    fixed->auth_bytes = 5u;
    fixed->capture_bytes = 6u;
    fixed->body_bytes = 7u;
    fixed->answer_max = 1024u;
    fixed->budget_ms = 15000u;
    fixed->blob_count = 1u;
}

static void t_verify_client_rules_parts_sum(ctest_t *test) {
    outcall_request_blobs fixed;
    uint32_t bytes = 0u;
    verify_client_rules_test_valid_blobs(&fixed);
    CHECK(test, verify_client_rules_parts_sum(&fixed, &bytes));
    CHECK_EQ_U64(test, bytes, 28);
    verify_client_rules_test_valid_blobs(&fixed);
    fixed.method_bytes = 0u;
    fixed.host_bytes = 0u;
    fixed.path_bytes = 0u;
    fixed.type_bytes = 0u;
    fixed.auth_bytes = 0u;
    fixed.capture_bytes = 0u;
    fixed.body_bytes = UINT32_MAX;
    CHECK(test, verify_client_rules_parts_sum(&fixed, &bytes));
    CHECK_EQ_U64(test, bytes, UINT32_MAX);
    fixed.method_bytes = 1u;
    CHECK(test, !verify_client_rules_parts_sum(&fixed, &bytes));
}

static void t_verify_client_rules_blob_slot_valid(ctest_t *test) {
    outcall_request_blobs fixed;
    verify_client_rules_test_valid_blobs(&fixed);
    CHECK(test, verify_client_rules_blob_slot_valid(&fixed, 0u));
    fixed.blob_encoding[0] = 4u;
    CHECK(test, verify_client_rules_blob_slot_valid(&fixed, 0u));
    fixed.blob_encoding[0] = 5u;
    CHECK(test, !verify_client_rules_blob_slot_valid(&fixed, 0u));
    fixed.blob_encoding[0] = 2u;
    fixed.blob_bytes[0] = 1048576u;
    CHECK(test, verify_client_rules_blob_slot_valid(&fixed, 0u));
    fixed.blob_bytes[0] = 1048577u;
    CHECK(test, !verify_client_rules_blob_slot_valid(&fixed, 0u));
    fixed.blob_bytes[0] = 0u;
    fixed.blob_place[0] = 65280u;
    CHECK(test, verify_client_rules_blob_slot_valid(&fixed, 0u));
    fixed.blob_place[0] = 65281u;
    CHECK(test, !verify_client_rules_blob_slot_valid(&fixed, 0u));
}

static void t_verify_client_rules_blob_fields_valid(ctest_t *test) {
    outcall_request_blobs fixed;
    verify_client_rules_test_valid_blobs(&fixed);
    CHECK(test, verify_client_rules_blob_fields_valid(&fixed));
    fixed.to_blob = 1u;
    CHECK(test, verify_client_rules_blob_fields_valid(&fixed));
    fixed.to_blob = 2u;
    CHECK(test, !verify_client_rules_blob_fields_valid(&fixed));
    fixed.to_blob = 0u;
    fixed.blob_count = 0u;
    CHECK(test, !verify_client_rules_blob_fields_valid(&fixed));
    fixed.blob_count = 4u;
    CHECK(test, verify_client_rules_blob_fields_valid(&fixed));
    fixed.blob_count = 5u;
    CHECK(test, !verify_client_rules_blob_fields_valid(&fixed));
    fixed.blob_count = 2u;
    fixed.blob_encoding[1] = 5u;
    CHECK(test, !verify_client_rules_blob_fields_valid(&fixed));
}

static void t_verify_client_rules_text_fields_valid(ctest_t *test) {
    outcall_request_blobs fixed;
    verify_client_rules_test_valid_blobs(&fixed);
    CHECK(test, verify_client_rules_text_fields_valid(&fixed));
    fixed.method_bytes = 16u;
    fixed.host_bytes = 253u;
    fixed.answer_max = 1048576u;
    CHECK(test, verify_client_rules_text_fields_valid(&fixed));
    fixed.method_bytes = 0u;
    CHECK(test, !verify_client_rules_text_fields_valid(&fixed));
    fixed.method_bytes = 17u;
    CHECK(test, !verify_client_rules_text_fields_valid(&fixed));
    fixed.method_bytes = 1u;
    fixed.host_bytes = 0u;
    CHECK(test, !verify_client_rules_text_fields_valid(&fixed));
    fixed.host_bytes = 254u;
    CHECK(test, !verify_client_rules_text_fields_valid(&fixed));
    fixed.host_bytes = 1u;
    fixed.answer_max = 1048577u;
    CHECK(test, !verify_client_rules_text_fields_valid(&fixed));
    fixed.answer_max = 1u;
    fixed.budget_ms = 15001u;
    CHECK(test, !verify_client_rules_text_fields_valid(&fixed));
}

static void t_verify_client_rules_build_valid(ctest_t *test) {
    outcall_request_blobs fixed;
    unsigned char tail[64] = {0};
    verify_client_rules_test_valid_blobs(&fixed);
    CHECK(test, verify_client_rules_build_valid(&fixed, tail, 28u, 8192u));
    CHECK(test, !verify_client_rules_build_valid(&fixed, NULL, 28u, 8192u));
    CHECK(test, !verify_client_rules_build_valid(&fixed, NULL, 0u, 8192u));
    CHECK(test, !verify_client_rules_build_valid(&fixed, tail, 28u, 27u));
    CHECK(test, !verify_client_rules_build_valid(&fixed, tail, 27u, 8192u));
    fixed.body_bytes = 8171u;
    CHECK(test, verify_client_rules_build_valid(&fixed, tail, 8192u, 8192u));
    fixed.body_bytes = 8172u;
    CHECK(test, !verify_client_rules_build_valid(&fixed, tail, 8193u, 8193u));
    fixed.method_bytes = 0u;
    CHECK(test, !verify_client_rules_build_valid(&fixed, tail, 28u, 8192u));
    verify_client_rules_test_valid_blobs(&fixed);
    fixed.blob_count = 0u;
    CHECK(test, !verify_client_rules_build_valid(&fixed, tail, 28u, 8192u));
}

static void t_verify_client_rules_fill_go_fields(ctest_t *test) {
    outcall_request_blobs fixed = {0};
    ev_head head = {.len = 32u, .kind = 7u, .reserved = 0u, .seq = 77u, .cause = 1u, .time_us = 2};
    outcall_go event = {.starts = 11u, .start_by_us = -5, .deadline_us = 900, .budget_ms = 12000u};
    verify_client_rules_fill_go_fields(&fixed, &head, &event);
    CHECK_EQ_U64(test, fixed.starts, 11);
    CHECK_EQ_U64(test, fixed.go_seq, 77);
    CHECK_EQ_I64(test, fixed.start_by_us, -5);
    CHECK_EQ_I64(test, fixed.deadline_us, 900);
    CHECK_EQ_U64(test, fixed.budget_ms, 12000);
    event.budget_ms = 20000u;
    verify_client_rules_fill_go_fields(&fixed, &head, &event);
    CHECK_EQ_U64(test, fixed.budget_ms, 15000);
}

static void t_verify_client_rules_body_of_blob(ctest_t *test) {
    const unsigned char window[5] = {1u, 2u, 3u, 4u, 5u};
    verify_client_rules_test_blob_store store = {.window = window, .bytes = 5u, .missing = false};
    ev_view view = verify_client_rules_test_view(&store, NULL, 0u);
    outcall_answered_blobs event = {0};
    core_str_t body = {0};
    event.in_blob = 1u;
    CHECK(test, verify_client_rules_body_of(&view, &event, 8u, &body));
    CHECK(test, body.ptr == (const char *)window);
    CHECK_EQ_U64(test, body.len, 5);
    CHECK(test, !verify_client_rules_body_of(&view, &event, 4u, &body));
    store.bytes = 9u;
    CHECK(test, !verify_client_rules_body_of(&view, &event, 8u, &body));
    store.missing = true;
    CHECK(test, !verify_client_rules_body_of(&view, &event, 8u, &body));
}

static void t_verify_client_rules_body_of_tail(ctest_t *test) {
    const unsigned char tail[10] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u};
    verify_client_rules_test_blob_store store = {0};
    ev_view view = verify_client_rules_test_view(&store, tail, 10u);
    outcall_answered_blobs event = {0};
    core_str_t body = {0};
    event.plain_bytes_1 = 2u;
    event.plain_bytes_2 = 1u;
    event.plain_bytes_3 = 1u;
    event.plain_bytes_4 = 0u;
    event.body_bytes = 3u;
    CHECK(test, verify_client_rules_body_of(&view, &event, 100u, &body));
    CHECK(test, body.ptr == (const char *)(tail + 4));
    CHECK_EQ_U64(test, body.len, 3);
    event.body_bytes = 7u;
    CHECK(test, !verify_client_rules_body_of(&view, &event, 100u, &body));
    event.body_bytes = 0u;
    event.plain_bytes_1 = 11u;
    CHECK(test, !verify_client_rules_body_of(&view, &event, 100u, &body));
    view.tail_bytes = 1u;
    event.plain_bytes_1 = 0u;
    event.body_bytes = 1u;
    view.tail = NULL;
    CHECK(test, !verify_client_rules_body_of(&view, &event, 100u, &body));
}

static void t_verify_client_rules_result_of_driver_maps_outcomes(ctest_t *test) {
    outcall_answered_blobs event = {0};
    outcall_result result;
    event.go_seq = 3u;
    event.status = 200u;
    event.outcome = 0u;
    event.exchanged = 1u;
    event.retry_after_s = 100u;
    verify_client_rules_result_of_driver(&event, &result);
    CHECK_EQ_U64(test, result.go_seq, 3);
    CHECK_EQ_U64(test, result.outcome, 0);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, result.http_status, 200);
    CHECK_EQ_U64(test, result.retry_after_s, 100);
    event.outcome = 6u;
    verify_client_rules_result_of_driver(&event, &result);
    CHECK_EQ_U64(test, result.outcome, 8);
    CHECK_EQ_U64(test, result.exchanged, 0);
    event.outcome = 9u;
    verify_client_rules_result_of_driver(&event, &result);
    CHECK_EQ_U64(test, result.outcome, 9);
    CHECK_EQ_U64(test, result.exchanged, 1);
}

static void t_verify_client_rules_result_of_driver_clamps(ctest_t *test) {
    outcall_answered_blobs event = {0};
    outcall_result result;
    event.outcome = 12u;
    event.status = 700u;
    event.retry_after_s = 4000u;
    event.exchanged = 0u;
    verify_client_rules_result_of_driver(&event, &result);
    CHECK_EQ_U64(test, result.outcome, 4);
    CHECK_EQ_U64(test, result.exchanged, 0);
    CHECK_EQ_U64(test, result.http_status, 0);
    CHECK_EQ_U64(test, result.retry_after_s, 3600);
    event.outcome = 1u;
    event.status = 599u;
    event.retry_after_s = 3600u;
    verify_client_rules_result_of_driver(&event, &result);
    CHECK_EQ_U64(test, result.outcome, 2);
    CHECK_EQ_U64(test, result.http_status, 599);
    CHECK_EQ_U64(test, result.retry_after_s, 3600);
}

static void t_verify_client_rules_answer_body(ctest_t *test) {
    const unsigned char window[2] = {4u, 5u};
    verify_client_rules_test_blob_store store = {.window = window, .bytes = 2u, .missing = false};
    ev_view view = verify_client_rules_test_view(&store, NULL, 0u);
    outcall_answered_blobs event = {0};
    core_str_t body = {0};
    event.in_blob = 1u;
    event.outcome = OUTCALL_OUTCOME_OK;
    CHECK(test, verify_client_rules_answer_body(0u, &view, &event, &body));
    CHECK_EQ_U64(test, body.len, 2);
    CHECK(test, !verify_client_rules_answer_body(1u, &view, &event, &body));
    event.outcome = OUTCALL_OUTCOME_TIMEOUT;
    CHECK(test, !verify_client_rules_answer_body(0u, &view, &event, &body));
    event.outcome = OUTCALL_OUTCOME_OK;
    store.bytes = 65536u;
    CHECK(test, verify_client_rules_answer_body(0u, &view, &event, &body));
    CHECK_EQ_U64(test, body.len, 65536);
    store.bytes = 65537u;
    CHECK(test, !verify_client_rules_answer_body(0u, &view, &event, &body));
}

CTEST_SUITE("verify_client_rules_wire",
    {"verify_client_rules_blob_bytes", t_verify_client_rules_blob_bytes},
    {"verify_client_rules_frame_blob_bytes", t_verify_client_rules_frame_blob_bytes},
    {"verify_client_rules_field_blob_bytes", t_verify_client_rules_field_blob_bytes},
    {"verify_client_rules_parts_sum", t_verify_client_rules_parts_sum},
    {"verify_client_rules_blob_slot_valid", t_verify_client_rules_blob_slot_valid},
    {"verify_client_rules_blob_fields_valid", t_verify_client_rules_blob_fields_valid},
    {"verify_client_rules_text_fields_valid", t_verify_client_rules_text_fields_valid},
    {"verify_client_rules_build_valid", t_verify_client_rules_build_valid},
    {"verify_client_rules_fill_go_fields", t_verify_client_rules_fill_go_fields},
    {"verify_client_rules_body_of_blob", t_verify_client_rules_body_of_blob},
    {"verify_client_rules_body_of_tail", t_verify_client_rules_body_of_tail},
    {"verify_client_rules_result_of_driver_maps_outcomes", t_verify_client_rules_result_of_driver_maps_outcomes},
    {"verify_client_rules_result_of_driver_clamps", t_verify_client_rules_result_of_driver_clamps},
    {"verify_client_rules_answer_body", t_verify_client_rules_answer_body})
