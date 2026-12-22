#include <string.h>

#include "systems/desk/work/verify_client_rules/verify_client_rules.h"

bool verify_client_rules_bytes_zero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        if (bytes[index] != 0u) return false;
    }
    return true;
}

uint32_t verify_client_rules_add_sat(uint32_t base, uint32_t delta) {
    if (UINT32_MAX - base < delta) return UINT32_MAX;
    return base + delta;
}

uint32_t verify_client_rules_bump(uint32_t value) {
    if (value == UINT32_MAX) return value;
    return value + 1u;
}

uint32_t verify_client_rules_timeout_limit(uint8_t timeout_set, uint32_t timeout_ticks) {
    if (timeout_set == 0u) return VERIFY_CLIENT_RULES_TIMEOUT_DEFAULT;
    if (timeout_ticks < VERIFY_CLIENT_RULES_TIMEOUT_MIN || timeout_ticks > VERIFY_CLIENT_RULES_TIMEOUT_MAX) {
        return VERIFY_CLIENT_RULES_TIMEOUT_DEFAULT;
    }
    return timeout_ticks;
}

uint32_t verify_client_rules_tick_delta(uint8_t fresh, const clock_tick *event) {
    if (fresh != 0u) return 1u;
    return event->missed == UINT32_MAX ? UINT32_MAX : event->missed + 1u;
}

bool verify_client_rules_tick_expires(uint32_t limit, const verify_client_rules_wait *wait,
                                      const clock_tick *event) {
    uint32_t next;
    if (wait->expired != 0u) return true;
    next = verify_client_rules_add_sat(wait->ticks, verify_client_rules_tick_delta(wait->fresh, event));
    return next >= limit;
}

bool verify_client_rules_asked_ok(const work_verify_asked *event) {
    if (event->question_code < WORK_QID_SESSION_ALIVE || event->question_code > WORK_QID_MAX) return false;
    if (event->step_index > WORK_STEP_INDEX_MAX) return false;
    return verify_client_rules_bytes_zero(event->reserved, sizeof event->reserved);
}

bool verify_client_rules_preview_ok(const work_preview_asked *event) {
    if (event->question_code < WORK_QID_SESSION_ALIVE || event->question_code > WORK_QID_MAX) return false;
    if (event->field_code < WORK_FIELD_TITLE || event->field_code > WORK_FIELD_MAX) return false;
    if (event->step_index > WORK_STEP_INDEX_MAX) return false;
    return verify_client_rules_bytes_zero(event->reserved, sizeof event->reserved);
}

bool verify_client_rules_screen_payload_ok(const work_screen_checks_loaded *event, ev_bytes tail) {
    if (event == NULL) return false;
    if (event->record_count == 0u || event->record_count > WORK_SCREEN_CHECKS_MAX) return false;
    if (tail.bytes == NULL) return false;
    return tail.len == (uint32_t)event->record_count * WORK_SCREEN_CHECK_BYTES;
}

bool verify_client_rules_asked_fields_ok(const work_verify_asked *event) {
    if (event == NULL) return false;
    if (event->step_index > WORK_STEP_INDEX_MAX) return false;
    if (event->question_code > WORK_QID_MAX) return false;
    return verify_client_rules_bytes_zero(event->reserved, sizeof event->reserved);
}

bool verify_client_rules_done_ok(const framecheck_done *event) {
    if (event == NULL) return false;
    return verify_client_rules_bytes_zero(event->reserved, sizeof event->reserved);
}

bool verify_client_rules_run_started_ok(const work_run_started *event) {
    if (event == NULL) return false;
    if (event->step_count == 0u || event->step_count > WORK_STEPS_MAX) return false;
    if ((event->flags & ~WORK_RUN_FLAG_MASK) != 0u) return false;
    return verify_client_rules_bytes_zero(event->reserved, sizeof event->reserved);
}

bool verify_client_rules_request_next(uint64_t current, uint64_t *out_request) {
    if (out_request == NULL) return false;
    if (current == UINT64_MAX) return false;
    *out_request = current + 1u;
    return true;
}

uint32_t verify_client_rules_frame_bytes_match(uint8_t valid, const uint8_t stored[WORK_HASH_BYTES],
                                               const uint8_t *hash, uint32_t bytes) {
    if (valid == 0u) return 0u;
    if (memcmp(stored, hash, WORK_HASH_BYTES) != 0) return 0u;
    return bytes;
}

uint8_t verify_client_rules_pending_screen_step(uint16_t step) {
    uint8_t out = 0u;
    memcpy(&out, &step, sizeof out);
    return out;
}

void verify_client_rules_control_replied(const work_verify_asked *event, work_verify_replied *replied) {
    memset(replied, 0, sizeof *replied);
    memcpy(replied->frame_hash, event->frame_hash, WORK_HASH_BYTES);
    replied->run_id = event->run_id;
    replied->step_index = event->step_index;
    replied->question_code = event->question_code;
    replied->answer_code = WORK_VERIFY_NO;
    replied->question_kind = WORK_QKIND_STEP;
}

bool verify_client_rules_control_candidate_steps_ok(const unsigned char *bytes, uint16_t count) {
    for (uint16_t index = 0u; index < count; index++) {
        work_control_check record;
        uint32_t offset = WORK_CONTROL_CHECKS_LOADED_BYTES +
                          (uint32_t)index * WORK_CONTROL_CHECK_BYTES;
        memcpy(&record, bytes + offset, sizeof record);
        if (record.step_index >= WORK_STEPS_MAX) return false;
    }
    return true;
}

bool verify_client_rules_control_wanted(const work_verify_asked *event, const work_control_check *record,
                                        uint64_t request_num, framecheck_wanted *wanted) {
    if (record->has_crop == 0u) return false;
    memset(wanted, 0, sizeof *wanted);
    wanted->request_num = request_num;
    memcpy(wanted->frame_hash, event->frame_hash, FRAMECHECK_HASH_BYTES);
    memcpy(wanted->ref_hash, record->crop_hash, FRAMECHECK_HASH_BYTES);
    wanted->left = record->left;
    wanted->top = record->top;
    wanted->width = record->width;
    wanted->height = record->height;
    wanted->kind = FRAMECHECK_KIND_CROP;
    wanted->tol_pct = record->tol_pct;
    wanted->delta = record->delta;
    return true;
}

uint16_t verify_client_rules_control_u16(uint32_t value) {
    uint16_t out = 0u;
    if (value > UINT16_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

const work_control_check *verify_client_rules_control_record(const work_control_check *records, uint16_t count,
                                                             uint16_t step_index) {
    if (records == NULL || count > WORK_CONTROL_CHECKS_MAX) return NULL;
    for (uint16_t index = 0u; index < count; index++) {
        if (records[index].step_index == step_index) return &records[index];
    }
    return NULL;
}

uint8_t verify_client_rules_landmark_cursor_of(uint32_t index) {
    uint8_t out = 0u;
    uint32_t next = (index + 1u) % VERIFY_CLIENT_RULES_LANDMARK_PLAYBOOKS;
    memcpy(&out, &next, sizeof out);
    return out;
}

static bool verify_client_rules_landmark_scan_header(const work_playbook_loaded *event, ev_bytes tail) {
    uint32_t expected;
    if (event == NULL || tail.bytes == NULL) return false;
    if (event->step_count == 0u || event->step_count > WORK_STEPS_MAX) return false;
    if (event->gate_step >= event->step_count) return false;
    expected = (uint32_t)event->step_count * WORK_STEP_BYTES;
    return tail.len == expected;
}

static bool verify_client_rules_landmark_scan_step(const unsigned char *bytes, uint16_t index, uint16_t *out_step) {
    work_step step;
    memcpy(&step, bytes + (uint32_t)index * WORK_STEP_BYTES, sizeof step);
    if ((step.flags & WORK_STEP_FLAG_LANDMARK) == 0u && step.question_code != WORK_QID_SESSION_ALIVE) return false;
    *out_step = index;
    return true;
}

verify_client_rules_landmark_scan verify_client_rules_landmark_scan_playbook(const work_playbook_loaded *event,
                                                                             ev_bytes tail) {
    verify_client_rules_landmark_scan scan = {0};
    if (!verify_client_rules_landmark_scan_header(event, tail)) return scan;
    scan.valid = 1u;
    for (uint16_t index = 0u; index < event->step_count; index++) {
        if (!verify_client_rules_landmark_scan_step(tail.bytes, index, &scan.step_index)) continue;
        scan.has_step = 1u;
        return scan;
    }
    return scan;
}

bool verify_client_rules_landmark_wanted_ok(const work_guest_landmark_wanted *event) {
    if (event == NULL) return false;
    if (event->check_id == 0u || event->site_id == 0u) return false;
    return verify_client_rules_bytes_zero(event->reserved, sizeof event->reserved);
}

bool verify_client_rules_landmark_match_args(bool state_present, const work_verify_asked *event,
                                             const uint16_t *screen_step, const uint16_t *position) {
    if (!state_present || event == NULL) return false;
    return screen_step != NULL && position != NULL;
}

bool verify_client_rules_landmark_request_matches(uint8_t checks_valid, uint8_t request_open,
                                                  const uint8_t request_hash[WORK_HASH_BYTES],
                                                  const uint8_t checks_hash[WORK_HASH_BYTES]) {
    if (checks_valid == 0u) return false;
    if (request_open == 0u) return false;
    return memcmp(request_hash, checks_hash, WORK_HASH_BYTES) == 0;
}
