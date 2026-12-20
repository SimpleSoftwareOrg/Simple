#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/evidence/tests/evidence_bench.h"

enum {
    EVIDENCE_FUZZ_HDR = 2,
    EVIDENCE_FUZZ_REC = 24,
    EVIDENCE_FUZZ_MAX_STEPS = 24
};

static evidence_state fuzz_state;
static evidence_state fuzz_saved;
static evidence_item fuzz_items[16];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint32_t fuzz_u32(const uint8_t *bytes, size_t offset) {
    uint32_t value = 0;
    for (size_t index = 0; index < 4; index++) {
        value |= (uint32_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static int64_t fuzz_i64(const uint8_t *bytes, size_t offset) {
    uint64_t value = 0;
    int64_t signed_val = 0;
    for (size_t index = 0; index < 8; index++) {
        value |= (uint64_t)bytes[offset + index] << (8u * index);
    }
    memcpy(&signed_val, &value, sizeof signed_val);
    return signed_val;
}

static void fuzz_seed_extreme(uint8_t mode) {
    memset(&fuzz_state, 0, sizeof fuzz_state);
    if ((mode & 3u) == 1u) {
        fuzz_state.short_span_s = UINT32_MAX;
        fuzz_state.keep_span_s = 1;
        fuzz_state.next_playbook_version = UINT32_MAX;
        fuzz_state.next_run_order = UINT32_MAX;
        fuzz_state.current_step_index = UINT16_MAX;
        fuzz_state.run_count = UINT32_MAX;
        fuzz_state.frame_count = UINT32_MAX;
    } else if ((mode & 3u) == 2u) {
        fuzz_state.has_active_run = 1;
        fuzz_state.active_run_id = 1;
        fuzz_state.runs[0].used = 1;
        fuzz_state.runs[0].run_id = 1;
        fuzz_state.runs[0].active = 1;
        fuzz_state.runs[0].tokens_in = UINT64_MAX;
        fuzz_state.runs[0].tokens_out = UINT64_MAX;
        fuzz_state.frames[0].used = 1;
        fuzz_state.frames[0].run_id = 1;
        fuzz_state.frames[0].retention_class = 255;
        fuzz_state.frames[0].captured_time_us = INT64_MIN;
    }
    fuzz_require(evidence_bench_preset(&fuzz_state));
}

static void fuzz_step_tail(uint8_t kind, const uint8_t *rec, int64_t time_us) {
    if (kind == 4u) {
        work_frame_removed event = {.removed_time_us = time_us, .run_id = fuzz_u32(rec, 1),
                                    .step_index = rec[5], .retention_class = rec[6]};
        evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, rec[7]);
        (void)evidence_bench_step_raw(WORK_FRAME_REMOVED, &event, sizeof event, time_us);
    } else if (kind == 5u) {
        work_run_ended event = {.run_id = fuzz_u32(rec, 1), .result = 1};
        (void)evidence_bench_step_raw(WORK_RUN_ENDED, &event, sizeof event, time_us);
    } else {
        (void)evidence_bench_tick(time_us);
    }
}

static void fuzz_step_record(const uint8_t *rec) {
    uint8_t kind = rec[0] % 7u;
    int64_t time_us = fuzz_i64(rec, 8);
    if (kind == 0u) {
        work_run_started event = {.run_id = fuzz_u32(rec, 1), .step_count = 1, .site_id = 1};
        (void)evidence_bench_step_raw(WORK_RUN_STARTED, &event, sizeof event, time_us);
    } else if (kind == 1u) {
        guest_screen_frame event = {.step_num = fuzz_u32(rec, 1), .short_lived = rec[5]};
        evidence_bench_fill(event.hash, WORK_HASH_BYTES, rec[6]);
        (void)evidence_bench_step_raw(EVIDENCE_BENCH_FOREIGN_FRAME, &event, sizeof event, time_us);
    } else if (kind == 2u) {
        work_verify_usage event = {.run_id = fuzz_u32(rec, 1), .tokens_in = UINT32_MAX,
                                   .tokens_out = UINT32_MAX, .step_index = rec[5],
                                   .question_code = rec[6], .answer_code = rec[7]};
        evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, rec[5]);
        (void)evidence_bench_step_raw(WORK_VERIFY_USAGE, &event, sizeof event, time_us);
    } else if (kind == 3u) {
        work_retention_set event = {.short_span_s = fuzz_u32(rec, 1), .keep_span_s = fuzz_u32(rec, 16)};
        (void)evidence_bench_step_raw(WORK_RETENTION_SET, &event, sizeof event, time_us);
    } else {
        fuzz_step_tail(kind, rec, time_us);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = EVIDENCE_FUZZ_HDR;
    uint32_t steps = 0;
    uint8_t probe_hash[WORK_HASH_BYTES];
    if (size < EVIDENCE_FUZZ_HDR + EVIDENCE_FUZZ_REC) return 0;
    fuzz_require(evidence_bench_open());
    fuzz_seed_extreme(data[0]);
    while (offset + EVIDENCE_FUZZ_REC <= size && steps < EVIDENCE_FUZZ_MAX_STEPS) {
        fuzz_step_record(data + offset);
        offset += EVIDENCE_FUZZ_REC;
        steps += 1u;
    }
    (void)evidence_bench_tick(INT64_MAX);
    (void)evidence_bench_tick(INT64_MIN);
    evidence_bench_fill(probe_hash, WORK_HASH_BYTES, data[1]);
    (void)evidence_hash_fate(evidence_bench_state(), probe_hash);
    (void)evidence_list_run(evidence_bench_state(), 1, fuzz_items, 16);
    memcpy(&fuzz_saved, evidence_bench_state(), sizeof fuzz_saved);
    fuzz_require(evtest_kit_refold(evidence_bench_kit()) == EVTEST_OK);
    fuzz_require(memcmp(&fuzz_saved, evidence_bench_state(), sizeof fuzz_saved) == 0);
    return 0;
}
