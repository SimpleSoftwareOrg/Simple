#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/run/tests/run_bench.h"

enum { RUN_FUZZ_HDR = 2, RUN_FUZZ_MAX_STEPS = 20, RUN_FUZZ_REC_BYTES = 16 };

static run_state fuzz_state;
static run_state fuzz_saved;
static run_step fuzz_steps[4];
static unsigned char fuzz_payload[128];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint32_t fuzz_u32(const uint8_t *bytes, size_t size, size_t offset) {
    uint32_t value = 0;
    for (size_t index = 0; index < 4 && offset + index < size; index++) {
        value |= (uint32_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static void fuzz_seed_state(uint8_t mode) {
    memset(&fuzz_state, 0, sizeof fuzz_state);
    if (mode % 4u == 1u) {
        fuzz_state.active = 1;
        fuzz_state.run_id = UINT32_MAX;
        fuzz_state.step_index = 250;
        fuzz_state.step_count = 200;
        fuzz_state.steps_taken = UINT32_MAX;
        fuzz_state.step_wait_ticks = UINT32_MAX;
        fuzz_state.total_wait_ticks = UINT32_MAX;
        fuzz_state.step_phase = 99;
    } else if (mode % 4u == 2u) {
        fuzz_state.active = 1;
        fuzz_state.run_id = 1;
        fuzz_state.step_count = 2;
        fuzz_state.step_index = 0;
        fuzz_state.step_phase = WORK_PHASE_CHECK;
        fuzz_state.steps[0].kind = WORK_STEP_CLICK;
        fuzz_state.steps[0].max_repeats = UINT32_MAX;
        fuzz_state.step_attempts = UINT32_MAX;
    } else if (mode % 4u == 3u) {
        fuzz_state.has_playbook = 1;
        fuzz_state.step_count = 2;
        fuzz_state.gate_step = 1;
        fuzz_state.step_cap = UINT32_MAX;
        fuzz_state.console_locked = 255;
        fuzz_state.gate_open = 255;
    }
    fuzz_require(run_bench_preset(&fuzz_state));
}

static void fuzz_copy_ev(const void *src, uint32_t bytes, uint16_t ev_kind, uint32_t *out_pair) {
    memcpy(fuzz_payload, src, bytes);
    out_pair[0] = ev_kind;
    out_pair[1] = bytes;
}

static void fuzz_build_start_event(const uint8_t *rec, uint32_t *out_pair) {
    work_site_start_allowed event = {0};
    run_bench_fill(event.job_id, WORK_JOB_ID_BYTES, rec[1]);
    run_bench_fill(event.pub_id, WORK_PUB_ID_BYTES, rec[2]);
    run_bench_fill(event.playbook_hash, WORK_HASH_BYTES, 17u);
    run_bench_fill(event.content_hash, WORK_HASH_BYTES, rec[3]);
    event.site_id = 7u;
    event.flags = rec[1] & WORK_RUN_FLAG_MASK;
    fuzz_copy_ev(&event, sizeof event, WORK_SITE_START_ALLOWED, out_pair);
}

static void fuzz_build_reply_event(const uint8_t *rec, uint32_t *out_pair) {
    work_verify_replied event = {0};
    run_bench_fill(event.frame_hash, WORK_HASH_BYTES, rec[1]);
    event.run_id = 1u;
    event.step_index = 0u;
    uint32_t raw_x = ((uint32_t)rec[2] << 8u) | (uint32_t)rec[3];
    uint32_t raw_y = ((uint32_t)rec[4] << 8u) | (uint32_t)rec[5];
    event.point_x = (uint16_t)(raw_x % 1400u);
    event.point_y = (uint16_t)(raw_y % 900u);
    event.question_code = WORK_QID_LOCATE_CONTROL;
    event.question_kind = WORK_QKIND_STEP;
    event.answer_code = (rec[6] & 1u) != 0u ? WORK_VERIFY_POINT : (uint8_t)(1u + rec[6] % 9u);
    fuzz_copy_ev(&event, sizeof event, WORK_VERIFY_REPLIED, out_pair);
}

static void fuzz_build_work_event(uint8_t choice, const uint8_t *rec, uint32_t *out_pair) {
    if (choice == 0u) {
        fuzz_build_start_event(rec, out_pair);
    } else if (choice == 1u) {
        work_tick event = {.count = fuzz_u32(rec, RUN_FUZZ_REC_BYTES, 1)};
        fuzz_copy_ev(&event, sizeof event, WORK_TICK, out_pair);
    } else if (choice == 2u) {
        guest_screen_frame event = {.frame_seq = 1, .step_num = 0u, .byte_len = 1024, .width = 1280, .height = 800};
        run_bench_fill(event.hash, WORK_HASH_BYTES, rec[1]);
        fuzz_copy_ev(&event, sizeof event, RUN_BENCH_FOREIGN_SCREEN_FRAME, out_pair);
    } else {
        fuzz_build_reply_event(rec, out_pair);
    }
}

static void fuzz_build_extra_event(uint8_t choice, const uint8_t *rec, uint32_t *out_pair) {
    if (choice == 8u) {
        work_preview_ended event = {.run_id = fuzz_u32(rec, RUN_FUZZ_REC_BYTES, 1), .step_index = rec[5],
                                    .passed = rec[6] & 1u, .stop_reason = rec[7], .fields_checked = rec[8]};
        fuzz_copy_ev(&event, sizeof event, WORK_PREVIEW_ENDED, out_pair);
    } else if (choice == 9u) {
        work_readback_ended event = {.run_id = fuzz_u32(rec, RUN_FUZZ_REC_BYTES, 1), .result = rec[5],
                                     .stop_reason = rec[6], .next_action = rec[7]};
        fuzz_copy_ev(&event, sizeof event, WORK_READBACK_ENDED, out_pair);
    } else {
        work_verify_answered event = {.run_id = fuzz_u32(rec, RUN_FUZZ_REC_BYTES, 1), .step_index = rec[5],
                                      .answer_code = rec[6]};
        fuzz_copy_ev(&event, sizeof event, WORK_VERIFY_ANSWERED, out_pair);
    }
}

static void fuzz_build_mods_event(const uint8_t *rec, uint32_t *out_pair) {
    work_playbook_mods_set hdr = {.step_count = 2u};
    run_bench_fill(hdr.playbook_hash, WORK_HASH_BYTES, rec[1]);
    memcpy(fuzz_payload, &hdr, sizeof hdr);
    fuzz_payload[sizeof hdr] = rec[2];
    fuzz_payload[sizeof hdr + 1u] = rec[3];
    out_pair[0] = WORK_PLAYBOOK_MODS_SET;
    out_pair[1] = (uint32_t)(sizeof hdr + 2u);
}

static void fuzz_build_event(const uint8_t *rec, uint32_t *out_pair) {
    uint8_t choice = rec[0] % 12u;
    if (choice == 11u) {
        fuzz_build_mods_event(rec, out_pair);
        return;
    }
    if (choice < 4u) {
        fuzz_build_work_event(choice, rec, out_pair);
    } else if (choice >= 8u) {
        fuzz_build_extra_event(choice, rec, out_pair);
    } else if (choice == 4u) {
        guest_console_locked event = {{0}};
        fuzz_copy_ev(&event, sizeof event, RUN_BENCH_FOREIGN_CONSOLE_LOCKED, out_pair);
    } else if (choice == 5u) {
        guest_console_unlocked event = {{0}};
        fuzz_copy_ev(&event, sizeof event, RUN_BENCH_FOREIGN_CONSOLE_UNLOCKED, out_pair);
    } else if (choice == 6u) {
        guest_input_refused event = {.reason = (uint16_t)(1u + rec[1] % 12u)};
        fuzz_copy_ev(&event, sizeof event, RUN_BENCH_FOREIGN_INPUT_REFUSED, out_pair);
    } else {
        guest_screen_refused event = {.reason = (uint16_t)(1u + rec[1] % 9u)};
        fuzz_copy_ev(&event, sizeof event, RUN_BENCH_FOREIGN_SCREEN_REFUSED, out_pair);
    }
}

static void fuzz_load_steps(uint8_t selector) {
    uint8_t kind = (uint8_t)(1u + selector % 6u);
    uint8_t flags = 0u;
    if ((selector & 2u) != 0u) {
        kind = WORK_STEP_MOVE;
        flags = WORK_STEP_FLAG_LOCATE;
    }
    run_bench_make_step(&fuzz_steps[0], kind, flags, 5);
    run_bench_make_step(&fuzz_steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 5);
    (void)run_bench_load(fuzz_steps, 2, 1, 20);
}

static void fuzz_check_step_invariants(void) {
    const run_state *state = run_bench_state();
    if (state->step_count > 0u && state->step_index < state->step_count &&
        state->step_index < RUN_MAX_STEPS && state->steps[state->step_index].kind == WORK_STEP_MOVE) {
        fuzz_require(!run_bench_has_output_kind(RUN_BENCH_FOREIGN_CLICK));
    }
    (void)run_current_state(state);
    (void)run_last_stop_reason(state);
    for (uint16_t slot = 0u; slot < 2u; slot++) {
        uint8_t mod = run_step_modifiers(state, slot);
        fuzz_require(mod == 0u || (mod == GUEST_MOD_SHIFT &&
                     state->steps[slot].kind == WORK_STEP_KEY && state->steps[slot].key_code == GUEST_KEY_TAB));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = RUN_FUZZ_HDR;
    uint32_t steps = 0;
    if (size < RUN_FUZZ_HDR + RUN_FUZZ_REC_BYTES) return 0;
    fuzz_require(run_bench_open());
    fuzz_seed_state(data[0]);
    if ((data[1] & 1u) != 0u) fuzz_load_steps(data[1]);
    while (offset + RUN_FUZZ_REC_BYTES <= size && steps < RUN_FUZZ_MAX_STEPS) {
        uint32_t out_pair[2] = {0, 0};
        evtest_rc result;
        memset(fuzz_payload, 0, sizeof fuzz_payload);
        fuzz_build_event(data + offset, out_pair);
        result = run_bench_step_raw((uint16_t)(out_pair[0] & 0xFFFFu), fuzz_payload, out_pair[1]);
        fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
        fuzz_check_step_invariants();
        offset += RUN_FUZZ_REC_BYTES;
        steps += 1u;
    }
    memcpy(&fuzz_saved, run_bench_state(), sizeof fuzz_saved);
    fuzz_require(evtest_kit_refold(run_bench_kit()) == EVTEST_OK);
    fuzz_require(memcmp(&fuzz_saved, run_bench_state(), sizeof fuzz_saved) == 0);
    return 0;
}
