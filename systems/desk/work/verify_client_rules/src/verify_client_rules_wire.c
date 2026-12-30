#include <string.h>

#include "systems/desk/work/verify_client_rules/verify_client_rules.h"

enum { DRIVER_BAD_ANSWER = 5 };
enum { EXCHANGED_AS_SAID = 0, EXCHANGED_NEVER = 1, EXCHANGED_ALWAYS = 2 };

static const uint8_t verify_client_rules_outcomes[12] = {
    OUTCALL_OUTCOME_OK, OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_UNREACHABLE,
    OUTCALL_OUTCOME_TIMEOUT, OUTCALL_OUTCOME_TOO_LARGE, OUTCALL_OUTCOME_BAD_ANSWER,
    OUTCALL_OUTCOME_NOT_CONFIGURED, OUTCALL_OUTCOME_LIMITED, OUTCALL_OUTCOME_TOO_LARGE,
    OUTCALL_OUTCOME_UNKNOWN, OUTCALL_OUTCOME_REFUSED, OUTCALL_OUTCOME_REFUSED
};

static const uint8_t verify_client_rules_exchange_modes[12] = {
    EXCHANGED_AS_SAID, EXCHANGED_AS_SAID, EXCHANGED_AS_SAID, EXCHANGED_AS_SAID, EXCHANGED_AS_SAID, EXCHANGED_AS_SAID,
    EXCHANGED_NEVER, EXCHANGED_NEVER, EXCHANGED_AS_SAID, EXCHANGED_ALWAYS, EXCHANGED_NEVER, EXCHANGED_NEVER
};

bool verify_client_rules_blob_bytes(const ev_view *view, const uint8_t *hash, uint32_t *out_bytes) {
    uint32_t bytes = 0u;
    const unsigned char *ptr = ev_view_blob(view, hash, &bytes);
    if (ptr == NULL) return false;
    *out_bytes = bytes;
    return true;
}

bool verify_client_rules_frame_blob_bytes(const ev_view *view, const uint8_t *hash, uint32_t max_bytes,
                                          uint32_t *out_bytes) {
    if (!verify_client_rules_blob_bytes(view, hash, out_bytes)) return false;
    return *out_bytes > 0u && *out_bytes <= max_bytes;
}

bool verify_client_rules_field_blob_bytes(const ev_view *view, const uint8_t *hash, uint32_t max_bytes,
                                          uint32_t *out_bytes) {
    if (!verify_client_rules_blob_bytes(view, hash, out_bytes)) return false;
    return *out_bytes <= max_bytes;
}

bool verify_client_rules_parts_sum(const outcall_request_blobs *fixed, uint32_t *out_bytes) {
    uint64_t total = (uint64_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes;
    total += (uint64_t)fixed->auth_bytes + fixed->capture_bytes + fixed->body_bytes;
    if (total > UINT32_MAX) return false;
    memcpy(out_bytes, &total, sizeof *out_bytes);
    return true;
}

bool verify_client_rules_blob_slot_valid(const outcall_request_blobs *fixed, uint8_t index) {
    if (fixed->blob_encoding[index] > OUTCALL_BLOB_ENC_MAX) return false;
    if (fixed->blob_bytes[index] > OUTCALL_ANSWER_MAX) return false;
    return fixed->blob_place[index] <= OUTCALL_REQUEST_BLOBS_TAIL_MAX;
}

bool verify_client_rules_blob_fields_valid(const outcall_request_blobs *fixed) {
    if (fixed->to_blob > 1u || fixed->blob_count == 0u || fixed->blob_count > OUTCALL_BLOB_PARTS_MAX) return false;
    for (uint8_t index = 0u; index < OUTCALL_BLOB_PARTS_MAX; index++) {
        if (!verify_client_rules_blob_slot_valid(fixed, index)) return false;
    }
    return true;
}

bool verify_client_rules_text_fields_valid(const outcall_request_blobs *fixed) {
    if (fixed->method_bytes < 1u || fixed->method_bytes > OUTCALL_METHOD_MAX) return false;
    if (fixed->host_bytes < 1u || fixed->host_bytes > OUTCALL_HOST_MAX) return false;
    if (fixed->answer_max > OUTCALL_ANSWER_MAX) return false;
    return fixed->budget_ms <= OUTCALL_BUDGET_MAX_MS;
}

bool verify_client_rules_build_valid(const outcall_request_blobs *fixed, const unsigned char *tail,
                                     uint32_t tail_bytes, uint32_t tail_cap) {
    uint32_t sum = 0u;
    if (tail == NULL && tail_bytes > 0u) return false;
    if (tail_bytes > tail_cap) return false;
    if (tail_bytes > VERIFY_CLIENT_RULES_TAIL_MAX) return false;
    if (!verify_client_rules_text_fields_valid(fixed)) return false;
    if (!verify_client_rules_blob_fields_valid(fixed)) return false;
    if (!verify_client_rules_parts_sum(fixed, &sum)) return false;
    return sum == tail_bytes;
}

void verify_client_rules_fill_go_fields(outcall_request_blobs *fixed, const ev_head *head,
                                        const outcall_go *event) {
    fixed->starts = event->starts;
    fixed->go_seq = head->seq;
    fixed->start_by_us = event->start_by_us;
    fixed->deadline_us = event->deadline_us;
    fixed->budget_ms = event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? event->budget_ms : OUTCALL_BUDGET_MAX_MS;
}

bool verify_client_rules_body_of(const ev_view *view, const outcall_answered_blobs *event, uint32_t max_bytes,
                                 core_str_t *body) {
    uint32_t blob_bytes = 0u;
    uint32_t tail_bytes = 0u;
    uint32_t plain_sum = (uint32_t)event->plain_bytes_1 + event->plain_bytes_2 +
                         event->plain_bytes_3 + event->plain_bytes_4;
    const unsigned char *ptr;
    if (event->in_blob != 0u) {
        ptr = ev_view_blob(view, event->blob_hash, &blob_bytes);
        if (ptr == NULL || blob_bytes > max_bytes) return false;
        *body = (core_str_t){(const char *)ptr, blob_bytes};
        return true;
    }
    ptr = ev_view_tail(view, &tail_bytes);
    if (plain_sum > tail_bytes || event->body_bytes > tail_bytes - plain_sum) return false;
    if (event->body_bytes > 0u && ptr == NULL) return false;
    *body = (core_str_t){event->body_bytes == 0u ? NULL : (const char *)(ptr + plain_sum), event->body_bytes};
    return true;
}

void verify_client_rules_result_of_driver(const outcall_answered_blobs *event, outcall_result *result) {
    uint8_t driver_outcome = event->outcome < sizeof verify_client_rules_outcomes ? event->outcome : DRIVER_BAD_ANSWER;
    uint8_t mode = verify_client_rules_exchange_modes[driver_outcome];
    memset(result, 0, sizeof *result);
    result->go_seq = event->go_seq;
    result->retry_after_s = event->retry_after_s <= OUTCALL_RETRY_AFTER_MAX
                                ? event->retry_after_s : OUTCALL_RETRY_AFTER_MAX;
    result->http_status = event->status <= OUTCALL_STATUS_MAX ? event->status : 0u;
    result->outcome = verify_client_rules_outcomes[driver_outcome];
    result->exchanged = mode == EXCHANGED_NEVER ? 0u : (mode == EXCHANGED_ALWAYS ? 1u : (event->exchanged != 0u ? 1u : 0u));
}

bool verify_client_rules_answer_body(uint8_t expired, const ev_view *view, const outcall_answered_blobs *event,
                                     core_str_t *body) {
    if (expired != 0u || event->outcome != OUTCALL_OUTCOME_OK) return false;
    return verify_client_rules_body_of(view, event, VERIFY_CLIENT_RULES_ANSWER_BODY_MAX, body);
}
