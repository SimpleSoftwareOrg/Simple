#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/evidence/tests/evidence_bench.h"

enum {
    EVIDENCE_FUZZ_HDR = 2,
    EVIDENCE_FUZZ_REC = 24,
    EVIDENCE_FUZZ_MAX_STEPS = 24,
    EVIDENCE_FUZZ_KINDS = 16
};

static evidence_state fuzz_state;
static evidence_state fuzz_saved;
static evidence_item fuzz_items[16];
static unsigned char fuzz_payload[8192];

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

static void evidence_audit_fuzz_fill(uint8_t *dest, uint32_t count, uint8_t seed) {
    for (uint32_t index = 0; index < count; index++) {
        dest[index] = (uint8_t)(seed + index);
    }
}

static uint32_t evidence_audit_fuzz_run_id(const uint8_t *rec) {
    uint32_t wide = fuzz_u32(rec, 1);
    if ((rec[0] & 0x80u) != 0u) return wide;
    return (wide % 16u) + 1u;
}

static void evidence_audit_fuzz_seed_runs(evidence_state *state) {
    memset(state, 0, sizeof *state);
    state->run_count = 256;
    state->next_run_order = 256;
    state->frame_count = 256;
    for (uint32_t index = 0; index < 256; index++) {
        state->runs[index].used = 1;
        state->runs[index].run_id = index + 1u;
        state->runs[index].order_rank = index + 1u;
        state->frames[index].used = 1;
        state->frames[index].run_id = index + 1u;
        state->frames[index].retention_class = WORK_RETENTION_SHORT;
    }
}

static void evidence_audit_fuzz_seed_frames(evidence_state *state) {
    memset(state, 0, sizeof *state);
    state->run_count = 2;
    state->next_run_order = 2;
    state->has_active_run = 1;
    state->active_run_id = 1;
    state->runs[0].used = 1;
    state->runs[0].run_id = 1;
    state->runs[0].order_rank = 1;
    state->runs[0].active = 1;
    state->runs[1].used = 1;
    state->runs[1].run_id = 2;
    state->runs[1].order_rank = 2;
    state->runs[1].active = 1;
    state->runs[1].frame_count = 4096;
    state->frame_count = 4096;
    for (uint32_t index = 0; index < 4096; index++) {
        state->frames[index].used = 1;
        state->frames[index].run_id = 2;
        state->frames[index].retention_class = WORK_RETENTION_KEEP;
    }
}

static void evidence_audit_fuzz_seed_exchanges(evidence_state *state) {
    memset(state, 0, sizeof *state);
    state->run_count = 2;
    state->next_run_order = 2;
    state->has_active_run = 1;
    state->active_run_id = 1;
    state->runs[0].used = 1;
    state->runs[0].run_id = 1;
    state->runs[0].order_rank = 1;
    state->runs[0].active = 1;
    state->runs[1].used = 1;
    state->runs[1].run_id = 2;
    state->runs[1].order_rank = 2;
    state->runs[1].active = 1;
    state->runs[1].exchange_count = 4096;
    state->exchange_count = 4096;
    for (uint32_t index = 0; index < 4096; index++) {
        state->exchanges[index].used = 1;
        state->exchanges[index].run_id = 2;
        state->exchanges[index].order_seq = index + 1u;
    }
}

static void evidence_audit_fuzz_seed_playbooks(evidence_state *state) {
    memset(state, 0, sizeof *state);
    state->playbook_count = 64;
    state->next_playbook_version = 64;
    for (uint32_t index = 0; index < 64; index++) {
        evidence_audit_fuzz_fill(state->playbooks[index].playbook_hash, WORK_HASH_BYTES, (uint8_t)(100u + index));
        state->playbooks[index].version = index + 1u;
        state->playbooks[index].step_count = 1;
        state->playbooks[index].has_classes = 1;
        state->playbooks[index].used = 1;
        state->playbooks[index].step_classes[0] = WORK_RETENTION_KEEP;
    }
}

static void evidence_audit_fuzz_seed_removals(evidence_state *state) {
    memset(state, 0, sizeof *state);
    state->run_count = 1;
    state->next_run_order = 1;
    state->has_active_run = 1;
    state->active_run_id = 1;
    state->runs[0].used = 1;
    state->runs[0].run_id = 1;
    state->runs[0].order_rank = 1;
    state->runs[0].active = 1;
    state->runs[0].frame_count = 70;
    state->frame_count = 70;
    for (uint32_t index = 0; index < 70; index++) {
        state->frames[index].used = 1;
        state->frames[index].run_id = 1;
        state->frames[index].retention_class = WORK_RETENTION_SHORT;
    }
}

static void evidence_audit_fuzz_seed_shape(uint8_t shape, evidence_state *state) {
    if (shape == 1u) evidence_audit_fuzz_seed_runs(state);
    else if (shape == 2u) evidence_audit_fuzz_seed_frames(state);
    else if (shape == 3u) evidence_audit_fuzz_seed_exchanges(state);
    else if (shape == 4u) evidence_audit_fuzz_seed_playbooks(state);
    else if (shape == 5u) evidence_audit_fuzz_seed_removals(state);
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
    } else {
        evidence_audit_fuzz_seed_shape((uint8_t)((mode >> 2) & 7u), &fuzz_state);
    }
    fuzz_require(evidence_bench_preset(&fuzz_state));
}

static void evidence_audit_fuzz_playbook(const uint8_t *rec, int64_t time_us) {
    work_playbook_loaded header = {0};
    uint16_t count = (uint16_t)(rec[2] % 66u);
    uint32_t total = (uint32_t)sizeof header + (uint32_t)count * WORK_STEP_BYTES;
    evidence_audit_fuzz_fill(header.playbook_hash, WORK_HASH_BYTES, rec[3]);
    header.step_count = count;
    header.gate_step = count > 0u ? (uint16_t)(count - 1u) : 0u;
    memset(fuzz_payload, 0, total);
    memcpy(fuzz_payload, &header, sizeof header);
    if (count > 0u) {
        work_step step = {0};
        step.kind = (uint8_t)((rec[6] % 6u) + 1u);
        step.flags = rec[6];
        step.question_code = rec[7];
        memcpy(fuzz_payload + sizeof header, &step, sizeof step);
    }
    (void)evidence_bench_step_raw(WORK_PLAYBOOK_LOADED, fuzz_payload, total, time_us);
}

static void evidence_audit_fuzz_step_classes(const uint8_t *rec, int64_t time_us) {
    work_step_classes_set header = {0};
    uint16_t count = (uint16_t)(rec[2] % 66u);
    uint32_t total = (uint32_t)sizeof header + (uint32_t)count * WORK_STEP_CLASS_BYTES;
    evidence_audit_fuzz_fill(header.playbook_hash, WORK_HASH_BYTES, rec[3]);
    header.step_count = count;
    memcpy(fuzz_payload, &header, sizeof header);
    for (uint16_t index = 0; index < count; index++) {
        fuzz_payload[sizeof header + index] = (uint8_t)(rec[6] % 4u);
    }
    (void)evidence_bench_step_raw(WORK_STEP_CLASSES_SET, fuzz_payload, total, time_us);
}

static void evidence_audit_fuzz_control_one(const uint8_t *rec, int64_t time_us) {
    uint8_t kind = (uint8_t)(rec[0] % EVIDENCE_FUZZ_KINDS);
    if (kind == 0u) {
        work_run_started event = {.run_id = evidence_audit_fuzz_run_id(rec), .step_count = 1, .site_id = 1};
        evidence_audit_fuzz_fill(event.playbook_hash, WORK_HASH_BYTES, rec[3]);
        (void)evidence_bench_step_raw(WORK_RUN_STARTED, &event, sizeof event, time_us);
    } else if (kind == 1u) {
        guest_screen_frame event = {.step_num = fuzz_u32(rec, 1), .short_lived = rec[5]};
        evidence_bench_fill(event.hash, WORK_HASH_BYTES, rec[6]);
        (void)evidence_bench_step_raw(EVIDENCE_BENCH_FOREIGN_FRAME, &event, sizeof event, time_us);
    } else if (kind == 2u) {
        work_verify_usage event = {.run_id = evidence_audit_fuzz_run_id(rec), .tokens_in = UINT32_MAX,
                                   .tokens_out = UINT32_MAX, .step_index = rec[5],
                                   .question_code = rec[6], .answer_code = rec[7]};
        evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, rec[3]);
        (void)evidence_bench_step_raw(WORK_VERIFY_USAGE, &event, sizeof event, time_us);
    } else if (kind == 3u) {
        work_retention_set event = {.short_span_s = fuzz_u32(rec, 1), .keep_span_s = fuzz_u32(rec, 16)};
        (void)evidence_bench_step_raw(WORK_RETENTION_SET, &event, sizeof event, time_us);
    } else if (kind == 4u) {
        work_frame_removed event = {.removed_time_us = time_us, .run_id = evidence_audit_fuzz_run_id(rec),
                                    .step_index = rec[5], .retention_class = rec[6]};
        evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, rec[7]);
        (void)evidence_bench_step_raw(WORK_FRAME_REMOVED, &event, sizeof event, time_us);
    } else if (kind == 5u) {
        work_run_ended event = {.run_id = evidence_audit_fuzz_run_id(rec), .result = 1};
        (void)evidence_bench_step_raw(WORK_RUN_ENDED, &event, sizeof event, time_us);
    }
}

static void evidence_audit_fuzz_verify_events(uint8_t kind, const uint8_t *rec, int64_t time_us) {
    uint32_t run_id = evidence_audit_fuzz_run_id(rec);
    uint16_t step_index = (uint16_t)(rec[5] % 66u);
    if (kind == 10u) {
        work_verify_asked event = {.run_id = run_id, .step_index = step_index,
                                   .question_code = (uint8_t)((rec[6] % 8u) + 1u)};
        evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, rec[7]);
        (void)evidence_bench_step_raw(WORK_VERIFY_ASKED, &event, sizeof event, time_us);
    } else if (kind == 11u) {
        work_verify_answered event = {.run_id = run_id, .step_index = step_index,
                                      .question_code = (uint8_t)((rec[6] % 8u) + 1u),
                                      .answer_code = (uint8_t)((rec[7] % 9u) + 1u)};
        evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, rec[3]);
        (void)evidence_bench_step_raw(WORK_VERIFY_ANSWERED, &event, sizeof event, time_us);
    } else if (kind == 12u) {
        work_verify_replied event = {.run_id = run_id, .step_index = step_index,
                                     .question_code = (uint8_t)((rec[6] % 8u) + 1u),
                                     .answer_code = (uint8_t)((rec[7] % 9u) + 1u),
                                     .question_kind = rec[3]};
        evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, rec[4]);
        (void)evidence_bench_step_raw(WORK_VERIFY_REPLIED, &event, sizeof event, time_us);
    }
}

static void evidence_audit_fuzz_steps(const uint8_t *rec, int64_t time_us) {
    uint8_t kind = (uint8_t)(rec[0] % EVIDENCE_FUZZ_KINDS);
    uint32_t run_id = evidence_audit_fuzz_run_id(rec);
    uint16_t step_index = (uint16_t)(rec[5] % 66u);
    if (kind == 6u) evidence_audit_fuzz_playbook(rec, time_us);
    else if (kind == 7u) evidence_audit_fuzz_step_classes(rec, time_us);
    else if (kind == 8u) {
        work_step_started event = {.run_id = run_id, .step_index = step_index,
                                   .step_kind = (uint8_t)((rec[3] % 6u) + 1u), .phase = rec[4],
                                   .attempt = (uint32_t)rec[7] + 1u};
        (void)evidence_bench_step_raw(WORK_STEP_STARTED, &event, sizeof event, time_us);
    } else if (kind == 9u) {
        work_step_ended event = {.run_id = run_id, .step_index = step_index,
                                 .result = (uint8_t)((rec[6] % 4u) + 1u),
                                 .stop_reason = (uint8_t)(rec[7] % 12u)};
        (void)evidence_bench_step_raw(WORK_STEP_ENDED, &event, sizeof event, time_us);
    } else if (kind >= 10u && kind <= 12u) {
        evidence_audit_fuzz_verify_events(kind, rec, time_us);
    } else if (kind == 13u) {
        work_readback_started event = {.run_id = run_id, .try_index = 1, .max_tries = 3,
                                       .trigger = WORK_RB_TRIGGER_SUBMIT};
        (void)evidence_bench_step_raw(WORK_READBACK_STARTED, &event, sizeof event, time_us);
    } else if (kind == 14u) {
        work_readback_ended event = {.run_id = run_id, .result = WORK_RB_RES_LIVE,
                                     .next_action = WORK_NEXT_NONE, .stop_reason = WORK_STOP_NONE};
        (void)evidence_bench_step_raw(WORK_READBACK_ENDED, &event, sizeof event, time_us);
    } else if (kind == 15u) {
        (void)evidence_bench_tick(time_us);
    }
}

static void evidence_audit_fuzz_probe_pack(const uint8_t *data) {
    work_step_classes_set header = {0};
    uint8_t classes[64];
    unsigned char buffer[160];
    for (uint32_t index = 0; index < 64; index++) classes[index] = (uint8_t)((data[1] + index) % 4u);
    header.step_count = (uint16_t)(data[2] % 66u);
    const work_step_classes_set *header_ptr = (data[1] & 1u) != 0u ? &header : NULL;
    const uint8_t *classes_ptr = (data[1] & 2u) != 0u ? classes : NULL;
    unsigned char *buffer_ptr = (data[1] & 4u) != 0u ? buffer : NULL;
    (void)evidence_pack_step_classes(header_ptr, classes_ptr, buffer_ptr, (uint32_t)data[3] % 160u);
}

static void evidence_audit_fuzz_probe_selectors(const uint8_t *data) {
    evidence_run_info info;
    evidence_fate fate;
    uint8_t hash[WORK_HASH_BYTES];
    uint64_t tokens_in = 0;
    uint64_t tokens_out = 0;
    uint32_t run_id = (uint32_t)data[1] + 1u;
    evidence_bench_fill(hash, WORK_HASH_BYTES, data[2]);
    (void)evidence_get_run((data[1] & 1u) != 0u ? NULL : evidence_bench_state(), run_id,
                           (data[1] & 2u) != 0u ? NULL : &info);
    (void)evidence_run_tokens((data[1] & 4u) != 0u ? NULL : evidence_bench_state(), run_id,
                              (data[1] & 8u) != 0u ? NULL : &tokens_in,
                              (data[1] & 16u) != 0u ? NULL : &tokens_out);
    fate = evidence_hash_fate((data[1] & 32u) != 0u ? NULL : evidence_bench_state(),
                              (data[1] & 64u) != 0u ? NULL : hash);
    (void)fate;
    (void)evidence_list_run((data[1] & 128u) != 0u ? NULL : evidence_bench_state(), run_id, fuzz_items, 16u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = EVIDENCE_FUZZ_HDR;
    uint32_t steps = 0;
    uint8_t probe_hash[WORK_HASH_BYTES];
    if (size < EVIDENCE_FUZZ_HDR + EVIDENCE_FUZZ_REC) return 0;
    fuzz_require(evidence_bench_open());
    fuzz_seed_extreme(data[0]);
    while (offset + EVIDENCE_FUZZ_REC <= size && steps < EVIDENCE_FUZZ_MAX_STEPS) {
        const uint8_t *rec = data + offset;
        uint8_t kind = (uint8_t)(rec[0] % EVIDENCE_FUZZ_KINDS);
        int64_t time_us = fuzz_i64(rec, 8);
        if (kind <= 5u) evidence_audit_fuzz_control_one(rec, time_us);
        else evidence_audit_fuzz_steps(rec, time_us);
        offset += EVIDENCE_FUZZ_REC;
        steps += 1u;
    }
    evidence_audit_fuzz_probe_pack(data);
    evidence_audit_fuzz_probe_selectors(data);
    (void)evidence_bench_tick(INT64_MAX);
    (void)evidence_bench_tick(INT64_MIN);
    evidence_bench_fill(probe_hash, WORK_HASH_BYTES, data[1]);
    (void)evidence_hash_fate(evidence_bench_state(), probe_hash);
    (void)evidence_list_run(evidence_bench_state(), 1, fuzz_items, 16);
    (void)evidence_newest_frame(evidence_bench_state(), 1, probe_hash);
    memcpy(&fuzz_saved, evidence_bench_state(), sizeof fuzz_saved);
    fuzz_require(evtest_kit_refold(evidence_bench_kit()) == EVTEST_OK);
    fuzz_require(memcmp(&fuzz_saved, evidence_bench_state(), sizeof fuzz_saved) == 0);
    return 0;
}
