#include "lib/mod/outcall/catalog/outcall_catalog.h"

static const ev_field outcall_want_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(outcall_want, call), .count = 1},
    {.name = "service", .scalar = EV_U16, .offset = offsetof(outcall_want, service), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(outcall_want, operation), .count = 1},
    {.name = "budget_ms", .scalar = EV_U32, .offset = offsetof(outcall_want, budget_ms), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_BUDGET_MAX_MS},
    {.name = "attempts_max", .scalar = EV_U8, .offset = offsetof(outcall_want, attempts_max), .count = 1,
     .bounded = true, .low = 1, .high = OUTCALL_ATTEMPTS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(outcall_want, reserved), .count = OUTCALL_WANT_RESERVED_BYTES},
    {.name = "arg", .scalar = EV_U8, .offset = offsetof(outcall_want, arg), .count = OUTCALL_ARG_BYTES},
};

static const ev_field outcall_go_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(outcall_go, starts), .count = 1},
    {.name = "start_by_us", .scalar = EV_I64, .offset = offsetof(outcall_go, start_by_us), .count = 1},
    {.name = "deadline_us", .scalar = EV_I64, .offset = offsetof(outcall_go, deadline_us), .count = 1},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(outcall_go, call), .count = 1},
    {.name = "service", .scalar = EV_U16, .offset = offsetof(outcall_go, service), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(outcall_go, operation), .count = 1},
    {.name = "budget_ms", .scalar = EV_U32, .offset = offsetof(outcall_go, budget_ms), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_BUDGET_MAX_MS},
    {.name = "attempt", .scalar = EV_U8, .offset = offsetof(outcall_go, attempt), .count = 1,
     .bounded = true, .low = 1, .high = OUTCALL_ATTEMPTS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(outcall_go, reserved), .count = OUTCALL_GO_RESERVED_BYTES},
    {.name = "arg", .scalar = EV_U8, .offset = offsetof(outcall_go, arg), .count = OUTCALL_ARG_BYTES},
};

static const ev_field outcall_result_fields[] = {
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(outcall_result, go_seq), .count = 1},
    {.name = "retry_after_s", .scalar = EV_U32, .offset = offsetof(outcall_result, retry_after_s), .count = 1},
    {.name = "commands", .scalar = EV_U32, .offset = offsetof(outcall_result, commands), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(outcall_result, http_status), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_STATUS_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(outcall_result, outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_OUTCOME_STORED_MAX},
    {.name = "exchanged", .scalar = EV_U8, .offset = offsetof(outcall_result, exchanged), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(outcall_result, reserved), .count = OUTCALL_RESULT_RESERVED_BYTES},
    {.name = "done_arg", .scalar = EV_U8, .offset = offsetof(outcall_result, done_arg), .count = OUTCALL_DONE_ARG_BYTES},
};

static const ev_field outcall_done_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(outcall_done, call), .count = 1},
    {.name = "service", .scalar = EV_U16, .offset = offsetof(outcall_done, service), .count = 1},
    {.name = "operation", .scalar = EV_U16, .offset = offsetof(outcall_done, operation), .count = 1},
    {.name = "retry_after_s", .scalar = EV_U32, .offset = offsetof(outcall_done, retry_after_s), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_RETRY_AFTER_MAX},
    {.name = "commands", .scalar = EV_U32, .offset = offsetof(outcall_done, commands), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(outcall_done, http_status), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_STATUS_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(outcall_done, outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_OUTCOME_STORED_MAX},
    {.name = "attempts", .scalar = EV_U8, .offset = offsetof(outcall_done, attempts), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_ATTEMPTS_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(outcall_done, reserved), .count = 1},
    {.name = "done_arg", .scalar = EV_U8, .offset = offsetof(outcall_done, done_arg), .count = OUTCALL_DONE_ARG_BYTES},
};

static const ev_field outcall_request_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(outcall_request, starts), .count = 1},
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(outcall_request, go_seq), .count = 1},
    {.name = "start_by_us", .scalar = EV_I64, .offset = offsetof(outcall_request, start_by_us), .count = 1},
    {.name = "deadline_us", .scalar = EV_I64, .offset = offsetof(outcall_request, deadline_us), .count = 1},
    {.name = "budget_ms", .scalar = EV_U32, .offset = offsetof(outcall_request, budget_ms), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_BUDGET_MAX_MS},
    {.name = "answer_max", .scalar = EV_U32, .offset = offsetof(outcall_request, answer_max), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_ANSWER_MAX},
    {.name = "method_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request, method_bytes), .count = 1,
     .bounded = true, .low = 1, .high = OUTCALL_METHOD_MAX},
    {.name = "host_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request, host_bytes), .count = 1,
     .bounded = true, .low = 1, .high = OUTCALL_HOST_MAX},
    {.name = "path_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request, path_bytes), .count = 1},
    {.name = "type_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request, type_bytes), .count = 1},
    {.name = "auth_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request, auth_bytes), .count = 1},
    {.name = "capture_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request, capture_bytes), .count = 1},
    {.name = "body_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(outcall_request, body_bytes), .count = 1},
    {.name = "to_blob", .scalar = EV_U8, .offset = offsetof(outcall_request, to_blob), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(outcall_request, reserved), .count = OUTCALL_REQUEST_RESERVED_BYTES},
};

static const ev_field outcall_answered_fields[] = {
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(outcall_answered, go_seq), .count = 1},
    {.name = "retry_after_s", .scalar = EV_U32, .offset = offsetof(outcall_answered, retry_after_s), .count = 1},
    {.name = "body_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered, body_bytes), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_ANSWERED_TAIL_MAX},
    {.name = "captured", .scalar = EV_U32, .offset = offsetof(outcall_answered, captured), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_CAPTURED_MAX},
    {.name = "status", .scalar = EV_U16, .offset = offsetof(outcall_answered, status), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_STATUS_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(outcall_answered, outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_ANSWERED_OUTCOME_MAX},
    {.name = "in_blob", .scalar = EV_U8, .offset = offsetof(outcall_answered, in_blob), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "exchanged", .scalar = EV_U8, .offset = offsetof(outcall_answered, exchanged), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "plain_count", .scalar = EV_U8, .offset = offsetof(outcall_answered, plain_count), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_MAX},
    {.name = "plain_state", .scalar = EV_U8, .offset = offsetof(outcall_answered, plain_state), .count = OUTCALL_PLAIN_MAX,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_STATE_MAX},
    {.name = "plain_bytes_1", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered, plain_bytes_1), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "plain_bytes_2", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered, plain_bytes_2), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "plain_bytes_3", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered, plain_bytes_3), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "plain_bytes_4", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered, plain_bytes_4), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(outcall_answered, reserved), .count = OUTCALL_ANSWERED_RESERVED_BYTES},
    {.name = "plain_number", .scalar = EV_U64, .offset = offsetof(outcall_answered, plain_number), .count = OUTCALL_PLAIN_MAX},
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(outcall_answered, blob_hash), .count = OUTCALL_HASH_BYTES},
};

static const ev_field outcall_request_blobs_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(outcall_request_blobs, starts), .count = 1},
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(outcall_request_blobs, go_seq), .count = 1},
    {.name = "start_by_us", .scalar = EV_I64, .offset = offsetof(outcall_request_blobs, start_by_us), .count = 1},
    {.name = "deadline_us", .scalar = EV_I64, .offset = offsetof(outcall_request_blobs, deadline_us), .count = 1},
    {.name = "budget_ms", .scalar = EV_U32, .offset = offsetof(outcall_request_blobs, budget_ms), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_BUDGET_MAX_MS},
    {.name = "answer_max", .scalar = EV_U32, .offset = offsetof(outcall_request_blobs, answer_max), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_ANSWER_MAX},
    {.name = "method_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_blobs, method_bytes), .count = 1,
     .bounded = true, .low = 1, .high = OUTCALL_METHOD_MAX},
    {.name = "host_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_blobs, host_bytes), .count = 1,
     .bounded = true, .low = 1, .high = OUTCALL_HOST_MAX},
    {.name = "path_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_blobs, path_bytes), .count = 1},
    {.name = "type_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_blobs, type_bytes), .count = 1},
    {.name = "auth_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_blobs, auth_bytes), .count = 1},
    {.name = "capture_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_blobs, capture_bytes), .count = 1},
    {.name = "body_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_blobs, body_bytes), .count = 1},
    {.name = "to_blob", .scalar = EV_U8, .offset = offsetof(outcall_request_blobs, to_blob), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "blob_count", .scalar = EV_U8, .offset = offsetof(outcall_request_blobs, blob_count), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_BLOB_PARTS_MAX},
    {.name = "blob_encoding", .scalar = EV_U8, .offset = offsetof(outcall_request_blobs, blob_encoding), .count = OUTCALL_BLOB_PARTS_MAX,
     .bounded = true, .low = 0, .high = OUTCALL_BLOB_ENC_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(outcall_request_blobs, reserved),
     .count = OUTCALL_REQUEST_BLOBS_RESERVED_BYTES},
    {.name = "blob_bytes", .scalar = EV_U32, .offset = offsetof(outcall_request_blobs, blob_bytes), .count = OUTCALL_BLOB_PARTS_MAX,
     .bounded = true, .low = 0, .high = OUTCALL_ANSWER_MAX},
    {.name = "blob_place", .scalar = EV_U32, .offset = offsetof(outcall_request_blobs, blob_place), .count = OUTCALL_BLOB_PARTS_MAX,
     .bounded = true, .low = 0, .high = OUTCALL_REQUEST_BLOBS_TAIL_MAX},
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(outcall_request_blobs, blob_hash), .count = OUTCALL_BLOB_HASHES_BYTES},
};

static const ev_field outcall_answered_blobs_fields[] = {
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(outcall_answered_blobs, go_seq), .count = 1},
    {.name = "retry_after_s", .scalar = EV_U32, .offset = offsetof(outcall_answered_blobs, retry_after_s), .count = 1},
    {.name = "body_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered_blobs, body_bytes), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_ANSWERED_TAIL_MAX},
    {.name = "captured", .scalar = EV_U32, .offset = offsetof(outcall_answered_blobs, captured), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_CAPTURED_MAX},
    {.name = "status", .scalar = EV_U16, .offset = offsetof(outcall_answered_blobs, status), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_STATUS_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(outcall_answered_blobs, outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_ANSWERED_OUTCOME_MAX},
    {.name = "in_blob", .scalar = EV_U8, .offset = offsetof(outcall_answered_blobs, in_blob), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "exchanged", .scalar = EV_U8, .offset = offsetof(outcall_answered_blobs, exchanged), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "plain_count", .scalar = EV_U8, .offset = offsetof(outcall_answered_blobs, plain_count), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_MAX},
    {.name = "plain_state", .scalar = EV_U8, .offset = offsetof(outcall_answered_blobs, plain_state), .count = OUTCALL_PLAIN_MAX,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_STATE_MAX},
    {.name = "plain_bytes_1", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered_blobs, plain_bytes_1), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "plain_bytes_2", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered_blobs, plain_bytes_2), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "plain_bytes_3", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered_blobs, plain_bytes_3), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "plain_bytes_4", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered_blobs, plain_bytes_4), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(outcall_answered_blobs, reserved),
     .count = OUTCALL_ANSWERED_RESERVED_BYTES},
    {.name = "plain_number", .scalar = EV_U64, .offset = offsetof(outcall_answered_blobs, plain_number), .count = OUTCALL_PLAIN_MAX},
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(outcall_answered_blobs, blob_hash), .count = OUTCALL_HASH_BYTES},
};


static const ev_field outcall_request_headers_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(outcall_request_headers, starts), .count = 1},
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(outcall_request_headers, go_seq), .count = 1},
    {.name = "start_by_us", .scalar = EV_I64, .offset = offsetof(outcall_request_headers, start_by_us), .count = 1},
    {.name = "deadline_us", .scalar = EV_I64, .offset = offsetof(outcall_request_headers, deadline_us), .count = 1},
    {.name = "budget_ms", .scalar = EV_U32, .offset = offsetof(outcall_request_headers, budget_ms), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_BUDGET_MAX_MS},
    {.name = "answer_max", .scalar = EV_U32, .offset = offsetof(outcall_request_headers, answer_max), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_ANSWER_MAX},
    {.name = "method_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, method_bytes), .count = 1,
     .bounded = true, .low = 1, .high = OUTCALL_METHOD_MAX},
    {.name = "host_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, host_bytes), .count = 1,
     .bounded = true, .low = 1, .high = OUTCALL_HOST_MAX},
    {.name = "path_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, path_bytes), .count = 1},
    {.name = "type_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, type_bytes), .count = 1},
    {.name = "auth_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, auth_bytes), .count = 1},
    {.name = "capture_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, capture_bytes), .count = 1},
    {.name = "body_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, body_bytes), .count = 1},
    {.name = "to_blob", .scalar = EV_U8, .offset = offsetof(outcall_request_headers, to_blob), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "header_count", .scalar = EV_U8, .offset = offsetof(outcall_request_headers, header_count), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_HEADER_COUNT_MAX},
    {.name = "header_secret", .scalar = EV_U8, .offset = offsetof(outcall_request_headers, header_secret), .count = OUTCALL_HEADER_COUNT_MAX,
     .bounded = true, .low = 0, .high = OUTCALL_HEADER_KIND_MAX},
    {.name = "header_name_bytes_1", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, header_name_bytes_1), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_HEADER_NAME_MAX},
    {.name = "header_name_bytes_2", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, header_name_bytes_2), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_HEADER_NAME_MAX},
    {.name = "header_name_bytes_3", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, header_name_bytes_3), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_HEADER_NAME_MAX},
    {.name = "header_name_bytes_4", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, header_name_bytes_4), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_HEADER_NAME_MAX},
    {.name = "header_value_bytes_1", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, header_value_bytes_1), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_HEADER_TEMPLATE_MAX},
    {.name = "header_value_bytes_2", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, header_value_bytes_2), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_HEADER_TEMPLATE_MAX},
    {.name = "header_value_bytes_3", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, header_value_bytes_3), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_HEADER_TEMPLATE_MAX},
    {.name = "header_value_bytes_4", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_request_headers, header_value_bytes_4), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_HEADER_TEMPLATE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(outcall_request_headers, reserved),
     .count = OUTCALL_REQUEST_HEADERS_RESERVED_BYTES},
};

static const ev_field outcall_answered_headers_fields[] = {
    {.name = "go_seq", .scalar = EV_U64, .offset = offsetof(outcall_answered_headers, go_seq), .count = 1},
    {.name = "retry_after_s", .scalar = EV_U32, .offset = offsetof(outcall_answered_headers, retry_after_s), .count = 1},
    {.name = "body_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered_headers, body_bytes), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_ANSWERED_TAIL_MAX},
    {.name = "captured", .scalar = EV_U32, .offset = offsetof(outcall_answered_headers, captured), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_CAPTURED_MAX},
    {.name = "status", .scalar = EV_U16, .offset = offsetof(outcall_answered_headers, status), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_STATUS_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(outcall_answered_headers, outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_ANSWERED_OUTCOME_MAX},
    {.name = "in_blob", .scalar = EV_U8, .offset = offsetof(outcall_answered_headers, in_blob), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "exchanged", .scalar = EV_U8, .offset = offsetof(outcall_answered_headers, exchanged), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "plain_count", .scalar = EV_U8, .offset = offsetof(outcall_answered_headers, plain_count), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_MAX},
    {.name = "plain_state", .scalar = EV_U8, .offset = offsetof(outcall_answered_headers, plain_state), .count = OUTCALL_PLAIN_MAX,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_STATE_MAX},
    {.name = "plain_bytes_1", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered_headers, plain_bytes_1), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "plain_bytes_2", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered_headers, plain_bytes_2), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "plain_bytes_3", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered_headers, plain_bytes_3), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "plain_bytes_4", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(outcall_answered_headers, plain_bytes_4), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_PLAIN_TEXT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(outcall_answered_headers, reserved),
     .count = OUTCALL_ANSWERED_RESERVED_BYTES},
    {.name = "plain_number", .scalar = EV_U64, .offset = offsetof(outcall_answered_headers, plain_number), .count = OUTCALL_PLAIN_MAX},
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(outcall_answered_headers, blob_hash), .count = OUTCALL_HASH_BYTES},
};

const ev_entry outcall_want_entry = {
    .name = "outcall.want", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(outcall_want),
    .fields = outcall_want_fields, .field_count = sizeof outcall_want_fields / sizeof outcall_want_fields[0]};

const ev_entry outcall_go_entry = {
    .name = "outcall.go", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(outcall_go),
    .fields = outcall_go_fields, .field_count = sizeof outcall_go_fields / sizeof outcall_go_fields[0]};

const ev_entry outcall_result_entry = {
    .name = "outcall.result", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(outcall_result),
    .fields = outcall_result_fields, .field_count = sizeof outcall_result_fields / sizeof outcall_result_fields[0]};

const ev_entry outcall_done_entry = {
    .name = "outcall.done", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(outcall_done),
    .fields = outcall_done_fields, .field_count = sizeof outcall_done_fields / sizeof outcall_done_fields[0]};

const ev_entry outcall_request_entry = {
    .name = "outcall.request", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(outcall_request),
    .fields = outcall_request_fields, .field_count = sizeof outcall_request_fields / sizeof outcall_request_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = OUTCALL_TAIL_MAX};

const ev_entry outcall_answered_entry = {
    .name = "outcall.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(outcall_answered),
    .fields = outcall_answered_fields, .field_count = sizeof outcall_answered_fields / sizeof outcall_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = OUTCALL_ANSWERED_TAIL_MAX};

const ev_entry outcall_request_blobs_entry = {
    .name = "outcall.request_blobs", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(outcall_request_blobs),
    .fields = outcall_request_blobs_fields, .field_count = sizeof outcall_request_blobs_fields / sizeof outcall_request_blobs_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = OUTCALL_REQUEST_BLOBS_TAIL_MAX};

const ev_entry outcall_answered_blobs_entry = {
    .name = "outcall.answered_blobs", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(outcall_answered_blobs),
    .fields = outcall_answered_blobs_fields, .field_count = sizeof outcall_answered_blobs_fields / sizeof outcall_answered_blobs_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = OUTCALL_ANSWERED_TAIL_MAX};


const ev_entry outcall_request_headers_entry = {
    .name = "outcall.request_headers", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(outcall_request_headers),
    .fields = outcall_request_headers_fields, .field_count = sizeof outcall_request_headers_fields / sizeof outcall_request_headers_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = OUTCALL_REQUEST_HEADERS_TAIL_MAX};

const ev_entry outcall_answered_headers_entry = {
    .name = "outcall.answered_headers", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(outcall_answered_headers),
    .fields = outcall_answered_headers_fields, .field_count = sizeof outcall_answered_headers_fields / sizeof outcall_answered_headers_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = OUTCALL_ANSWERED_TAIL_MAX};

static const ev_entry *const outcall_entries[] = {
    &outcall_want_entry, &outcall_go_entry, &outcall_result_entry, &outcall_done_entry,
    &outcall_request_entry, &outcall_answered_entry,
    &outcall_request_blobs_entry, &outcall_answered_blobs_entry,
    &outcall_request_headers_entry, &outcall_answered_headers_entry};

const ev_catalog outcall_library = {
    .name = "outcall",
    .scope = EV_SCOPE_LIBRARY,
    .entries = outcall_entries,
    .entry_count = sizeof outcall_entries / sizeof outcall_entries[0],
};
