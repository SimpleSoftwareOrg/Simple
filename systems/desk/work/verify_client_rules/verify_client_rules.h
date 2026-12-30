#ifndef SYSTEMS_DESK_WORK_VERIFY_CLIENT_RULES_VERIFY_CLIENT_RULES_H
#define SYSTEMS_DESK_WORK_VERIFY_CLIENT_RULES_VERIFY_CLIENT_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    VERIFY_CLIENT_RULES_LANDMARK_PLAYBOOKS = 8,
    VERIFY_CLIENT_RULES_TAIL_MAX = 8192,
    VERIFY_CLIENT_RULES_ANSWER_BODY_MAX = 65536,
    VERIFY_CLIENT_RULES_TIMEOUT_DEFAULT = 5,
    VERIFY_CLIENT_RULES_TIMEOUT_MIN = 1,
    VERIFY_CLIENT_RULES_TIMEOUT_MAX = 60
};

typedef struct verify_client_rules_landmark_scan {
    uint16_t step_index;
    uint8_t valid;
    uint8_t has_step;
    uint8_t reserved[2];
} verify_client_rules_landmark_scan;

typedef struct verify_client_rules_wait {
    uint32_t ticks;
    uint8_t fresh;
    uint8_t expired;
} verify_client_rules_wait;

__attribute__((warn_unused_result)) bool verify_client_rules_bytes_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) uint32_t verify_client_rules_add_sat(uint32_t base, uint32_t delta);
__attribute__((warn_unused_result)) uint32_t verify_client_rules_bump(uint32_t value);
__attribute__((warn_unused_result)) uint32_t verify_client_rules_timeout_limit(uint8_t timeout_set, uint32_t timeout_ticks);
__attribute__((warn_unused_result)) uint32_t verify_client_rules_tick_delta(uint8_t fresh, const clock_tick *event);
__attribute__((warn_unused_result)) bool verify_client_rules_tick_expires(uint32_t limit, const verify_client_rules_wait *wait,
                                                                          const clock_tick *event);
__attribute__((warn_unused_result)) bool verify_client_rules_asked_ok(const work_verify_asked *event);
__attribute__((warn_unused_result)) bool verify_client_rules_preview_ok(const work_preview_asked *event);
__attribute__((warn_unused_result)) bool verify_client_rules_screen_payload_ok(const work_screen_checks_loaded *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool verify_client_rules_asked_fields_ok(const work_verify_asked *event);
__attribute__((warn_unused_result)) bool verify_client_rules_done_ok(const framecheck_done *event);
__attribute__((warn_unused_result)) bool verify_client_rules_run_started_ok(const work_run_started *event);
__attribute__((warn_unused_result)) bool verify_client_rules_request_next(uint64_t current, uint64_t *out_request);
__attribute__((warn_unused_result)) uint32_t verify_client_rules_frame_bytes_match(uint8_t valid, const uint8_t stored[WORK_HASH_BYTES],
                                                                                   const uint8_t *hash, uint32_t bytes);
__attribute__((warn_unused_result)) uint8_t verify_client_rules_pending_screen_step(uint16_t step);
__attribute__((warn_unused_result)) bool verify_client_rules_control_candidate_steps_ok(const unsigned char *bytes, uint16_t count);
void verify_client_rules_control_replied(const work_verify_asked *event, work_verify_replied *replied);
__attribute__((warn_unused_result)) bool verify_client_rules_control_wanted(const work_verify_asked *event, const work_control_check *record,
                                                                            uint64_t request_num, framecheck_wanted *wanted);
__attribute__((warn_unused_result)) uint16_t verify_client_rules_control_u16(uint32_t value);
__attribute__((warn_unused_result)) const work_control_check *verify_client_rules_control_record(const work_control_check *records, uint16_t count,
                                                                                                 uint16_t step_index);
__attribute__((warn_unused_result)) uint8_t verify_client_rules_landmark_cursor_of(uint32_t index);
__attribute__((warn_unused_result)) verify_client_rules_landmark_scan verify_client_rules_landmark_scan_playbook(const work_playbook_loaded *event,
                                                                                                                 ev_bytes tail);
__attribute__((warn_unused_result)) bool verify_client_rules_landmark_wanted_ok(const work_guest_landmark_wanted *event);
__attribute__((warn_unused_result)) bool verify_client_rules_landmark_match_args(bool state_present, const work_verify_asked *event,
                                                                                 const uint16_t *screen_step, const uint16_t *position);
__attribute__((warn_unused_result)) bool verify_client_rules_landmark_request_matches(uint8_t checks_valid, uint8_t request_open,
                                                                                      const uint8_t request_hash[WORK_HASH_BYTES],
                                                                                      const uint8_t checks_hash[WORK_HASH_BYTES]);

__attribute__((warn_unused_result)) bool verify_client_rules_blob_bytes(const ev_view *view, const uint8_t *hash, uint32_t *out_bytes);
__attribute__((warn_unused_result)) bool verify_client_rules_frame_blob_bytes(const ev_view *view, const uint8_t *hash, uint32_t max_bytes,
                                                                              uint32_t *out_bytes);
__attribute__((warn_unused_result)) bool verify_client_rules_field_blob_bytes(const ev_view *view, const uint8_t *hash, uint32_t max_bytes,
                                                                              uint32_t *out_bytes);
__attribute__((warn_unused_result)) bool verify_client_rules_parts_sum(const outcall_request_blobs *fixed, uint32_t *out_bytes);
__attribute__((warn_unused_result)) bool verify_client_rules_blob_slot_valid(const outcall_request_blobs *fixed, uint8_t index);
__attribute__((warn_unused_result)) bool verify_client_rules_blob_fields_valid(const outcall_request_blobs *fixed);
__attribute__((warn_unused_result)) bool verify_client_rules_text_fields_valid(const outcall_request_blobs *fixed);
__attribute__((warn_unused_result)) bool verify_client_rules_build_valid(const outcall_request_blobs *fixed, const unsigned char *tail,
                                                                         uint32_t tail_bytes, uint32_t tail_cap);
void verify_client_rules_fill_go_fields(outcall_request_blobs *fixed, const ev_head *head,
                                        const outcall_go *event);
__attribute__((warn_unused_result)) bool verify_client_rules_body_of(const ev_view *view, const outcall_answered_blobs *event, uint32_t max_bytes,
                                                                     core_str_t *body);
void verify_client_rules_result_of_driver(const outcall_answered_blobs *event, outcall_result *result);
__attribute__((warn_unused_result)) bool verify_client_rules_answer_body(uint8_t expired, const ev_view *view, const outcall_answered_blobs *event,
                                                                         core_str_t *body);

#endif
