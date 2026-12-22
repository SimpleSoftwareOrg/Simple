#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/verify_client_rules/verify_client_rules.h"

typedef struct verify_client_rules_fuzz_blob {
    const unsigned char *window;
    uint32_t bytes;
    bool missing;
} verify_client_rules_fuzz_blob;

static void verify_client_rules_fuzz_fill(void *dest, size_t bytes, const uint8_t *data, size_t size) {
    unsigned char *out = dest;
    for (size_t index = 0u; index < bytes; index++) {
        out[index] = size == 0u ? 0u : data[index % size];
    }
}

static uint8_t verify_client_rules_fuzz_byte(const uint8_t *data, size_t size, size_t index) {
    return size == 0u ? 0u : data[index % size];
}

static const unsigned char *verify_client_rules_fuzz_view_blob(const ev_view *view, const unsigned char *hash,
                                                               uint32_t *bytes) {
    const verify_client_rules_fuzz_blob *blob = view->host;
    (void)hash;
    if (blob->missing) return NULL;
    *bytes = blob->bytes;
    return blob->window;
}

static ev_view verify_client_rules_fuzz_make_view(verify_client_rules_fuzz_blob *blob, const uint8_t *data,
                                                  size_t size) {
    ev_view view;
    memset(&view, 0, sizeof view);
    view.host = blob;
    view.blob = verify_client_rules_fuzz_view_blob;
    view.tail = data;
    view.tail_bytes = (uint32_t)size;
    return view;
}

static void verify_client_rules_fuzz_events(const uint8_t *data, size_t size) {
    static work_verify_asked asked;
    static work_preview_asked preview;
    static framecheck_done done;
    static work_run_started started;
    static work_screen_checks_loaded screens;
    ev_bytes tail = {.bytes = data, .len = (uint32_t)size, .reserved = 0u};
    verify_client_rules_fuzz_fill(&asked, sizeof asked, data, size);
    verify_client_rules_fuzz_fill(&preview, sizeof preview, data, size);
    verify_client_rules_fuzz_fill(&done, sizeof done, data, size);
    verify_client_rules_fuzz_fill(&started, sizeof started, data, size);
    screens.record_count = (uint16_t)(verify_client_rules_fuzz_byte(data, size, 2u) % 130u);
    (void)verify_client_rules_asked_ok(&asked);
    (void)verify_client_rules_preview_ok(&preview);
    (void)verify_client_rules_screen_payload_ok(&screens, tail);
    (void)verify_client_rules_asked_fields_ok(&asked);
    (void)verify_client_rules_done_ok(&done);
    (void)verify_client_rules_run_started_ok(&started);
}

static void verify_client_rules_fuzz_limits(const uint8_t *data, size_t size) {
    uint64_t request_next = 0u;
    verify_client_rules_wait wait = {.ticks = (uint32_t)size,
                                     .fresh = verify_client_rules_fuzz_byte(data, size, 0u),
                                     .expired = verify_client_rules_fuzz_byte(data, size, 1u)};
    clock_tick tick = {.missed = (uint32_t)size, .at_s = 0u, .asked_s = 0u, .reserved = 0u};
    (void)verify_client_rules_bytes_zero(data, size % 32u);
    (void)verify_client_rules_add_sat((uint32_t)size, verify_client_rules_fuzz_byte(data, size, 0u));
    (void)verify_client_rules_bump((uint32_t)size);
    (void)verify_client_rules_timeout_limit(verify_client_rules_fuzz_byte(data, size, 0u) & 1u, (uint32_t)size);
    (void)verify_client_rules_request_next((uint64_t)size, &request_next);
    (void)verify_client_rules_tick_expires((uint32_t)size, &wait, &tick);
    (void)verify_client_rules_tick_delta(verify_client_rules_fuzz_byte(data, size, 4u), &tick);
}

static void verify_client_rules_fuzz_control(const uint8_t *data, size_t size) {
    static work_verify_asked asked;
    static work_control_check control;
    static work_control_check records[2];
    static framecheck_wanted target;
    static work_verify_replied replied;
    verify_client_rules_fuzz_fill(&asked, sizeof asked, data, size);
    verify_client_rules_fuzz_fill(&control, sizeof control, data, size);
    verify_client_rules_fuzz_fill(records, sizeof records, data, size);
    (void)verify_client_rules_control_wanted(&asked, &control, (uint64_t)size, &target);
    (void)verify_client_rules_control_u16((uint32_t)size);
    (void)verify_client_rules_control_record(records, 2u, (uint16_t)size);
    verify_client_rules_control_replied(&asked, &replied);
}

static void verify_client_rules_fuzz_control_bytes(const uint8_t *data, size_t size) {
    static framecheck_done done;
    static work_verify_asked asked;
    static work_control_check records[2];
    static unsigned char candidate[WORK_CONTROL_CHECKS_LOADED_BYTES + 4u * WORK_CONTROL_CHECK_BYTES];
    verify_client_rules_fuzz_fill(&done, sizeof done, data, size);
    verify_client_rules_fuzz_fill(&asked, sizeof asked, data, size);
    verify_client_rules_fuzz_fill(records, sizeof records, data, size);
    verify_client_rules_fuzz_fill(candidate, sizeof candidate, data, size);
    (void)verify_client_rules_frame_bytes_match(verify_client_rules_fuzz_byte(data, size, 3u), asked.frame_hash,
                                                done.digest, (uint32_t)size);
    (void)verify_client_rules_pending_screen_step((uint16_t)size);
    (void)verify_client_rules_control_candidate_steps_ok(
        candidate, (uint16_t)(verify_client_rules_fuzz_byte(data, size, 4u) % 5u));
    (void)verify_client_rules_control_record(records, 2u, (uint16_t)size);
}

static void verify_client_rules_fuzz_landmark(const uint8_t *data, size_t size) {
    static work_playbook_loaded playbook;
    static work_step steps[2];
    static work_guest_landmark_wanted wanted;
    static work_verify_asked asked;
    ev_bytes tail;
    verify_client_rules_landmark_scan scan;
    verify_client_rules_fuzz_fill(&playbook, sizeof playbook, data, size);
    verify_client_rules_fuzz_fill(steps, sizeof steps, data, size);
    verify_client_rules_fuzz_fill(&wanted, sizeof wanted, data, size);
    verify_client_rules_fuzz_fill(&asked, sizeof asked, data, size);
    playbook.step_count = (uint16_t)(verify_client_rules_fuzz_byte(data, size, 0u) % 3u);
    playbook.gate_step = verify_client_rules_fuzz_byte(data, size, 1u);
    tail = (ev_bytes){.bytes = (const unsigned char *)steps, .len = (uint32_t)sizeof steps, .reserved = 0u};
    scan = verify_client_rules_landmark_scan_playbook(&playbook, tail);
    if (scan.valid != 0u && scan.step_index >= playbook.step_count) abort();
    tail.len = verify_client_rules_fuzz_byte(data, size, 2u);
    (void)verify_client_rules_landmark_scan_playbook(&playbook, tail);
    (void)verify_client_rules_landmark_wanted_ok(&wanted);
    (void)verify_client_rules_landmark_match_args((size & 1u) != 0u, &asked, &(uint16_t){0}, &(uint16_t){0});
    (void)verify_client_rules_landmark_request_matches(verify_client_rules_fuzz_byte(data, size, 5u),
                                                       verify_client_rules_fuzz_byte(data, size, 6u),
                                                       asked.frame_hash, playbook.playbook_hash);
    (void)verify_client_rules_landmark_cursor_of((uint32_t)size);
}

static void verify_client_rules_fuzz_request(const uint8_t *data, size_t size,
                                             verify_client_rules_fuzz_blob *blob) {
    static outcall_request_blobs fixed;
    static ev_head head;
    static outcall_go go_event;
    uint32_t out_bytes = 0u;
    ev_view view = verify_client_rules_fuzz_make_view(blob, data, size);
    blob->missing = (verify_client_rules_fuzz_byte(data, size, 2u) & 1u) != 0u;
    blob->bytes = (uint32_t)size;
    blob->window = data;
    verify_client_rules_fuzz_fill(&fixed, sizeof fixed, data, size);
    verify_client_rules_fuzz_fill(&head, sizeof head, data, size);
    verify_client_rules_fuzz_fill(&go_event, sizeof go_event, data, size);
    (void)verify_client_rules_blob_bytes(&view, fixed.blob_hash, &out_bytes);
    (void)verify_client_rules_frame_blob_bytes(&view, fixed.blob_hash, (uint32_t)size, &out_bytes);
    (void)verify_client_rules_field_blob_bytes(&view, fixed.blob_hash, (uint32_t)size, &out_bytes);
    (void)verify_client_rules_parts_sum(&fixed, &out_bytes);
    (void)verify_client_rules_blob_slot_valid(&fixed, verify_client_rules_fuzz_byte(data, size, 3u) % 4u);
    (void)verify_client_rules_blob_fields_valid(&fixed);
    (void)verify_client_rules_text_fields_valid(&fixed);
    (void)verify_client_rules_build_valid(&fixed, data, (uint32_t)size, (uint32_t)size);
    verify_client_rules_fill_go_fields(&fixed, &head, &go_event);
}

static void verify_client_rules_fuzz_answer(const uint8_t *data, size_t size,
                                            verify_client_rules_fuzz_blob *blob) {
    static outcall_answered_blobs answered;
    static outcall_result result;
    static core_str_t body;
    ev_view view = verify_client_rules_fuzz_make_view(blob, data, size);
    verify_client_rules_fuzz_fill(&answered, sizeof answered, data, size);
    answered.plain_bytes_1 = (uint16_t)(verify_client_rules_fuzz_byte(data, size, 5u) % 16u);
    answered.plain_bytes_2 = (uint16_t)(verify_client_rules_fuzz_byte(data, size, 6u) % 16u);
    answered.plain_bytes_3 = (uint16_t)(verify_client_rules_fuzz_byte(data, size, 7u) % 16u);
    answered.plain_bytes_4 = (uint16_t)(verify_client_rules_fuzz_byte(data, size, 8u) % 16u);
    answered.body_bytes = verify_client_rules_fuzz_byte(data, size, 9u);
    (void)verify_client_rules_body_of(&view, &answered, (uint32_t)size, &body);
    verify_client_rules_result_of_driver(&answered, &result);
    (void)verify_client_rules_answer_body(verify_client_rules_fuzz_byte(data, size, 10u), &view, &answered, &body);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static verify_client_rules_fuzz_blob blob;
    if (size == 0u) return 0;
    verify_client_rules_fuzz_events(data, size);
    verify_client_rules_fuzz_limits(data, size);
    verify_client_rules_fuzz_control(data, size);
    verify_client_rules_fuzz_control_bytes(data, size);
    verify_client_rules_fuzz_landmark(data, size);
    verify_client_rules_fuzz_request(data, size, &blob);
    verify_client_rules_fuzz_answer(data, size, &blob);
    return 0;
}
