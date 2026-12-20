#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/verify/tests/verify_bench.h"

enum { VF_HDR = 2, VF_MAX_STEPS = 20, VF_REC_BYTES = 16 };

static verify_state vf_state;
static verify_state vf_saved;
static unsigned char vf_payload[160];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void vf_require(bool holds) {
    if (!holds) abort();
}

static uint32_t vf_u32(const uint8_t *bytes, size_t size, size_t offset) {
    uint32_t value = 0;
    for (size_t index = 0; index < 4 && offset + index < size; index++) {
        value |= (uint32_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static void vf_seed_state(uint8_t mode) {
    memset(&vf_state, 0, sizeof vf_state);
    if (mode % 4u == 1u) {
        vf_state.active = 1u;
        vf_state.run_id = UINT32_MAX;
        vf_state.step_count = 200u;
        vf_state.gate_step = 250u;
        vf_state.preview_phase = 99u;
        vf_state.preview_field_count = 255u;
        vf_state.preview_index = 255u;
    } else if (mode % 4u == 2u) {
        vf_state.readback_phase = VERIFY_RB_WAIT_VERIFY;
        vf_state.readback_run_id = 1u;
        vf_state.readback_step_count = 200u;
        vf_state.readback_step_index = 250u;
        vf_state.readback_tries = UINT16_MAX;
        vf_state.readback_max_tries = UINT16_MAX;
        vf_state.readback_wait_ticks = UINT32_MAX;
        vf_state.readback_url_len = UINT16_MAX;
    } else if (mode % 4u == 3u) {
        vf_state.active = 1u;
        vf_state.run_id = 1u;
        vf_state.console_locked = 255u;
        vf_state.lock_since_preview = 255u;
        vf_state.gate_open = 255u;
        vf_state.has_typed_hash = 255u;
    }
    vf_require(vb_preset(&vf_state));
}

static void vf_copy_ev(const void *src, uint32_t bytes, uint16_t ev_kind, uint32_t *out_pair) {
    memcpy(vf_payload, src, bytes);
    out_pair[0] = ev_kind;
    out_pair[1] = bytes;
}

static void vf_build_work_event(uint8_t choice, const uint8_t *rec, uint32_t *out_pair) {
    if (choice == 0u) {
        work_verify_replied event = {0};
        event.run_id = vf_u32(rec, VF_REC_BYTES, 1);
        event.step_index = rec[5];
        event.question_code = rec[6];
        event.answer_code = rec[7];
        event.question_kind = rec[8];
        vf_copy_ev(&event, sizeof event, WORK_VERIFY_REPLIED, out_pair);
    } else if (choice == 1u) {
        work_tick event = {.count = vf_u32(rec, VF_REC_BYTES, 1)};
        vf_copy_ev(&event, sizeof event, WORK_TICK, out_pair);
    } else if (choice == 2u) {
        guest_screen_frame event = {.frame_seq = 1, .byte_len = 1024, .width = 1280, .height = 800};
        vb_fill(event.hash, WORK_HASH_BYTES, rec[1]);
        vf_copy_ev(&event, sizeof event, VB_FOREIGN_SCREEN_FRAME, out_pair);
    } else {
        work_step_started event = {.run_id = vf_u32(rec, VF_REC_BYTES, 1), .step_index = rec[5], .phase = rec[6]};
        vf_copy_ev(&event, sizeof event, WORK_STEP_STARTED, out_pair);
    }
}

static void vf_build_event(const uint8_t *rec, uint32_t *out_pair) {
    uint8_t choice = rec[0] % 8u;
    if (choice < 4u) {
        vf_build_work_event(choice, rec, out_pair);
    } else if (choice == 4u) {
        work_step_ended event = {.run_id = vf_u32(rec, VF_REC_BYTES, 1), .step_index = rec[5], .result = rec[6]};
        vf_copy_ev(&event, sizeof event, WORK_STEP_ENDED, out_pair);
    } else if (choice == 5u) {
        work_run_ended event = {.run_id = vf_u32(rec, VF_REC_BYTES, 1), .result = rec[5], .next_action = rec[6]};
        vf_copy_ev(&event, sizeof event, WORK_RUN_ENDED, out_pair);
    } else if (choice == 6u) {
        guest_console_locked event = {{0}};
        vf_copy_ev(&event, sizeof event, VB_FOREIGN_CONSOLE_LOCKED, out_pair);
    } else {
        guest_console_unlocked event = {{0}};
        vf_copy_ev(&event, sizeof event, VB_FOREIGN_CONSOLE_UNLOCKED, out_pair);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = VF_HDR;
    uint32_t steps = 0;
    if (size < VF_HDR + VF_REC_BYTES) return 0;
    vf_require(vb_open());
    vf_seed_state(data[0]);
    while (offset + VF_REC_BYTES <= size && steps < VF_MAX_STEPS) {
        uint32_t out_pair[2] = {0, 0};
        evtest_rc result;
        memset(vf_payload, 0, sizeof vf_payload);
        vf_build_event(data + offset, out_pair);
        result = vb_step_raw((uint16_t)(out_pair[0] & 0xFFFFu), vf_payload, out_pair[1]);
        vf_require(result == EVTEST_OK || result == EVTEST_INVALID);
        (void)verify_gate_state(vb_state());
        (void)verify_preview_state(vb_state());
        (void)verify_readback_state(vb_state());
        vf_require(!vb_any_submit_emitted());
        offset += VF_REC_BYTES;
        steps += 1u;
    }
    memcpy(&vf_saved, vb_state(), sizeof vf_saved);
    vf_require(evtest_kit_refold(vb_kit()) == EVTEST_OK);
    vf_require(memcmp(&vf_saved, vb_state(), sizeof vf_saved) == 0);
    return 0;
}
