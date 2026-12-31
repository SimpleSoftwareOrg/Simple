#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/run_plan/run_plan.h"

enum { RUN_PLAN_FUZZ_TAIL_BYTES = WORK_TYPED_FIELD_BYTES * WORK_TYPED_FIELDS_MAX };

static run_state run_plan_fuzz_state;
static unsigned char run_plan_fuzz_tail[RUN_PLAN_FUZZ_TAIL_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint32_t run_plan_fuzz_u32(const uint8_t *data, size_t size, size_t offset) {
    uint32_t value = 0;
    for (size_t index = 0; index < 4u && offset + index < size; index++) {
        value |= (uint32_t)data[offset + index] << (8u * (uint32_t)index);
    }
    return value;
}

static void run_plan_fuzz_load(run_state *state, const uint8_t *data, size_t size) {
    size_t bytes = size;
    memset(state, 0, sizeof *state);
    if (bytes > sizeof *state) bytes = sizeof *state;
    if (bytes > 0u) memcpy(state, data, bytes);
}

static void run_plan_fuzz_request(const run_state *state, uint16_t step_index) {
    work_guest_blob_type_wanted event = {0};
    work_run_stop_wanted stop_wanted = {0};
    static const uint8_t other_job[WORK_JOB_ID_BYTES] = {0};
    bool ready = run_plan_bound_ready(state, state->active_job_id, step_index);
    bool runnable = run_plan_step_runnable(state, step_index);
    (void)run_plan_bound_ready(state, other_job, step_index);
    (void)run_plan_frame_ready(state);
    (void)run_plan_submit_step(state);
    (void)run_plan_stop_matches(state, &stop_wanted);
    if (run_plan_bound_type(state, 3u, step_index, &event)) {
        if (event.site_id != 3u || event.reserved != 0u) abort();
    }
    if (runnable && !ready) abort();
}

static void run_plan_fuzz_typed(const run_state *state, uint16_t requested_count) {
    run_plan_typed_scan scan;
    work_typed_content content;
    work_typed_fields header;
    run_plan_typed_scan raw = {0};
    if (run_plan_typed_begin(state, &scan, &content, &header)) {
        if (scan.count == 0u || scan.count > WORK_TYPED_FIELDS_MAX) abort();
        if (header.field_count != scan.count) abort();
        if (!run_plan_typed_write(state, &scan, run_plan_fuzz_tail, sizeof run_plan_fuzz_tail)) abort();
    }
    raw.count = requested_count;
    (void)run_plan_typed_write(state, &raw, run_plan_fuzz_tail, sizeof run_plan_fuzz_tail);
}

static void run_plan_fuzz_ticks(const run_state *state, uint32_t delta, uint8_t byte_value) {
    work_run_wanted wanted = {0};
    work_run_started started;
    run_plan_stop stop = {0};
    uint8_t action;
    (void)run_plan_wanted_problem(state, &wanted);
    run_plan_build_started(state, &wanted, &started);
    (void)run_plan_readback_wait_limit(state);
    (void)run_plan_verify_timeout_limit(state);
    action = run_plan_work_tick_action(state, delta, &stop);
    if (action > RUN_PLAN_TICK_STOP) abort();
    action = run_plan_clock_tick_action(state, delta, delta, &stop);
    if (action > RUN_PLAN_TICK_STOP) abort();
    (void)run_plan_stop_gate(byte_value);
    (void)run_plan_stop_refusal(state);
}

static void run_plan_fuzz_events(const run_state *state, uint32_t delta, uint32_t other) {
    work_preview_ended preview = {0};
    work_readback_ended readback = {0};
    work_run_stop_detail detail = {0};
    work_step_ended step_ended;
    work_run_ended run_ended;
    work_rejected rejected;
    run_plan_stop_ctx ctx = {0};
    run_plan_stop stop = {0};
    preview.fields_checked = (uint8_t)(delta & 0xFFu);
    run_plan_preview_stop(state, &preview, &detail, &stop);
    readback.result = (uint8_t)(delta & 3u);
    readback.stop_reason = (uint8_t)((delta >> 2u) & 0x3Fu);
    readback.next_action = (uint8_t)((delta >> 8u) & 0x3Fu);
    run_plan_readback_ended(state, &readback, &run_ended);
    run_plan_step_ended_for_stop(&ctx, (uint16_t)(delta & 0xFFFFu), stop, &step_ended);
    run_plan_run_ended_for_stop(&ctx, (uint16_t)(delta & 0xFFFFu), stop, &run_ended);
    run_plan_reject_event(delta, (uint16_t)(other & 0xFFFFu), (uint16_t)(delta & 0xFFFFu), &rejected);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint16_t step_index;
    uint16_t requested_count;
    uint32_t delta;
    uint32_t other;
    if (size == 0u) return 0;
    run_plan_fuzz_load(&run_plan_fuzz_state, data, size);
    step_index = (uint16_t)(data[0] % 70u);
    requested_count = (uint16_t)(size > 1u ? data[1] : 0u);
    delta = run_plan_fuzz_u32(data, size, 0u);
    other = run_plan_fuzz_u32(data, size, 4u);
    run_plan_fuzz_request(&run_plan_fuzz_state, step_index);
    run_plan_fuzz_typed(&run_plan_fuzz_state, requested_count);
    run_plan_fuzz_ticks(&run_plan_fuzz_state, delta, data[0]);
    run_plan_fuzz_events(&run_plan_fuzz_state, delta, other);
    return 0;
}
