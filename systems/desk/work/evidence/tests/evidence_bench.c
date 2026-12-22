#include <string.h>

#include "systems/desk/work/evidence/tests/evidence_bench.h"

enum {
    EVIDENCE_BENCH_AREA_BYTES = 2097152,
    EVIDENCE_BENCH_STEP_BYTES = 65536,
    EVIDENCE_BENCH_JOURNAL_BYTES = 2097152,
    EVIDENCE_BENCH_SYSTEM = 1
};

static _Alignas(8) unsigned char bench_area[EVIDENCE_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[EVIDENCE_BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_pack_buf[8192];
static evidence_state bench_storage;
static evtest_kit bench_evkit;

static const ev_entry *const bench_foreign_entries[] = {
    &guest_screen_frame_entry,
    &clock_tick_entry,
    &clock_wake_entry,
};

static const ev_catalog bench_foreign = {
    .name = "desk.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = bench_foreign_entries,
    .entry_count = 3,
};

static const ev_bind bench_binds[] = {
    {0, EVIDENCE_BENCH_FOREIGN_FRAME},
    {1, EVIDENCE_BENCH_FOREIGN_CLOCK_TICK},
    {2, EVIDENCE_BENCH_FOREIGN_CLOCK_WAKE},
};

static const ev_instance bench_instances[] = {
    {.module = &evidence_module, .state = &bench_storage, .state_bytes = sizeof bench_storage,
     .binds = bench_binds, .bind_count = 3},
};

static const ev_subsystem bench_subsystem = {
    .name = "work",
    .catalog = &work_catalog,
    .instances = bench_instances,
    .instance_count = 1,
};

static const ev_kind_ref bench_inputs[] = {
    {WORK_PLAYBOOK_LOADED, &work_playbook_loaded_entry},
    {WORK_STEP_CLASSES_SET, &work_step_classes_set_entry},
    {WORK_RETENTION_SET, &work_retention_set_entry},
    {WORK_RUN_STARTED, &work_run_started_entry},
    {WORK_STEP_STARTED, &work_step_started_entry},
    {WORK_STEP_ENDED, &work_step_ended_entry},
    {WORK_VERIFY_ASKED, &work_verify_asked_entry},
    {WORK_VERIFY_ANSWERED, &work_verify_answered_entry},
    {WORK_VERIFY_REPLIED, &work_verify_replied_entry},
    {WORK_VERIFY_USAGE, &work_verify_usage_entry},
    {WORK_READBACK_STARTED, &work_readback_started_entry},
    {WORK_READBACK_ENDED, &work_readback_ended_entry},
    {WORK_RUN_ENDED, &work_run_ended_entry},
    {WORK_FRAME_REMOVED, &work_frame_removed_entry},
    {WORK_TICK, &work_tick_entry},
    {EVIDENCE_BENCH_FOREIGN_FRAME, &guest_screen_frame_entry},
    {EVIDENCE_BENCH_FOREIGN_CLOCK_TICK, &clock_tick_entry},
};

bool evidence_bench_open(void) {
    evtest_config config = {.system_name = "desk", .subsystem = &bench_subsystem, .foreign = &bench_foreign,
                            .module = "work.evidence", .area = bench_area, .area_bytes = sizeof bench_area,
                            .system_number = EVIDENCE_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = EVIDENCE_BENCH_STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    memset(&bench_storage, 0, sizeof bench_storage);
    return evtest_kit_open(&bench_evkit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *evidence_bench_kit(void) {
    return &bench_evkit;
}

const evidence_state *evidence_bench_state(void) {
    return &bench_storage;
}

bool evidence_bench_preset(const evidence_state *state) {
    return evtest_kit_preset(&bench_evkit, "work.evidence", state, sizeof *state) == EVTEST_OK;
}

void evidence_bench_fill(uint8_t *dest, uint32_t count, uint8_t seed) {
    for (uint32_t index = 0; index < count; index++) {
        uint32_t value = ((uint32_t)seed + index) & 0xFFu;
        memcpy(&dest[index], &value, 1u);
    }
}

int64_t evidence_bench_time_us(int64_t offset_sec) {
    return ((int64_t)EVIDENCE_BENCH_BASE_SEC + offset_sec) * (int64_t)EVIDENCE_BENCH_USEC;
}

evtest_rc evidence_bench_step_raw(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = time_us, .stored = true};
    return evtest_kit_step(&bench_evkit, &event);
}

evtest_rc evidence_bench_load_playbook(uint8_t hash_seed, const work_step *steps, uint16_t count, int64_t time_us) {
    work_playbook_loaded header = {0};
    uint32_t tail_bytes = (uint32_t)count * WORK_STEP_BYTES;
    if (WORK_PLAYBOOK_LOADED_BYTES + tail_bytes > sizeof bench_pack_buf) return EVTEST_INVALID;
    evidence_bench_fill(header.playbook_hash, WORK_HASH_BYTES, hash_seed);
    header.step_count = count;
    header.gate_step = count;
    if (header.gate_step > 0u) header.gate_step -= 1u;
    memcpy(bench_pack_buf, &header, sizeof header);
    if (tail_bytes > 0u) memcpy(bench_pack_buf + sizeof header, steps, tail_bytes);
    return evidence_bench_step_raw(WORK_PLAYBOOK_LOADED, bench_pack_buf, sizeof header + tail_bytes, time_us);
}

evtest_rc evidence_bench_set_classes(uint8_t hash_seed, const uint8_t *classes, uint16_t count, int64_t time_us) {
    work_step_classes_set header = {0};
    uint32_t bytes;
    evidence_bench_fill(header.playbook_hash, WORK_HASH_BYTES, hash_seed);
    header.step_count = count;
    bytes = evidence_pack_step_classes(&header, classes, bench_pack_buf, sizeof bench_pack_buf);
    if (bytes == 0u) return EVTEST_INVALID;
    return evidence_bench_step_raw(WORK_STEP_CLASSES_SET, bench_pack_buf, bytes, time_us);
}

evtest_rc evidence_bench_set_retention(uint32_t short_s, uint32_t keep_s, int64_t time_us) {
    work_retention_set event = {.short_span_s = short_s, .keep_span_s = keep_s};
    return evidence_bench_step_raw(WORK_RETENTION_SET, &event, sizeof event, time_us);
}

evtest_rc evidence_bench_start_run(uint32_t run_id, uint8_t playbook_seed, uint8_t approval_seed, int64_t time_us) {
    work_run_started event = {0};
    uint32_t job_val = run_id & 0xFFu;
    uint32_t pub_val = (run_id + 1u) & 0xFFu;
    uint8_t job_seed = 0;
    uint8_t pub_seed = 0;
    memcpy(&job_seed, &job_val, 1u);
    memcpy(&pub_seed, &pub_val, 1u);
    evidence_bench_fill(event.job_id, WORK_JOB_ID_BYTES, job_seed);
    evidence_bench_fill(event.pub_id, WORK_PUB_ID_BYTES, pub_seed);
    evidence_bench_fill(event.playbook_hash, WORK_HASH_BYTES, playbook_seed);
    evidence_bench_fill(event.content_hash, WORK_HASH_BYTES, approval_seed);
    event.run_id = run_id;
    event.step_count = 4;
    event.site_id = 1;
    return evidence_bench_step_raw(WORK_RUN_STARTED, &event, sizeof event, time_us);
}

evtest_rc evidence_bench_end_run(uint32_t run_id, uint8_t result, int64_t time_us) {
    work_run_ended event = {0};
    event.run_id = run_id;
    event.result = result;
    return evidence_bench_step_raw(WORK_RUN_ENDED, &event, sizeof event, time_us);
}

evtest_rc evidence_bench_frame(const evidence_bench_frame_args *args) {
    guest_screen_frame event = {0};
    event.frame_seq = 1;
    event.step_num = args->step_num;
    event.byte_len = 1024;
    event.width = 1280;
    event.height = 800;
    event.short_lived = args->short_lived;
    evidence_bench_fill(event.hash, WORK_HASH_BYTES, args->hash_seed);
    return evidence_bench_step_raw(EVIDENCE_BENCH_FOREIGN_FRAME, &event, sizeof event, args->time_us);
}

evtest_rc evidence_bench_verify_asked(const evidence_bench_verify_args *args) {
    work_verify_asked event = {0};
    evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, args->hash_seed);
    event.run_id = args->run_id;
    event.step_index = args->step_index;
    event.question_code = args->question_code;
    return evidence_bench_step_raw(WORK_VERIFY_ASKED, &event, sizeof event, args->time_us);
}

evtest_rc evidence_bench_verify_answered(const evidence_bench_verify_args *args) {
    work_verify_answered event = {0};
    evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, args->hash_seed);
    event.run_id = args->run_id;
    event.step_index = args->step_index;
    event.question_code = args->question_code;
    event.answer_code = args->answer_code;
    return evidence_bench_step_raw(WORK_VERIFY_ANSWERED, &event, sizeof event, args->time_us);
}

evtest_rc evidence_bench_verify_usage(const evidence_bench_verify_args *args) {
    work_verify_usage event = {0};
    evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, args->hash_seed);
    event.run_id = args->run_id;
    event.step_index = args->step_index;
    event.question_code = args->question_code;
    event.answer_code = args->answer_code;
    event.tokens_in = args->tokens_in;
    event.tokens_out = args->tokens_out;
    return evidence_bench_step_raw(WORK_VERIFY_USAGE, &event, sizeof event, args->time_us);
}

evtest_rc evidence_bench_tick(int64_t time_us) {
    work_tick event = {.count = 1};
    return evidence_bench_step_raw(WORK_TICK, &event, sizeof event, time_us);
}

evtest_rc evidence_bench_clock_tick(int64_t time_us, uint32_t missed) {
    clock_tick event = {.missed = missed};
    return evidence_bench_step_raw(EVIDENCE_BENCH_FOREIGN_CLOCK_TICK, &event, sizeof event, time_us);
}

evtest_rc evidence_bench_restart(int64_t time_us) {
    return evtest_kit_start(&bench_evkit, 2u, time_us);
}

uint32_t evidence_bench_outputs(void) {
    return evtest_output_count(&bench_evkit.bench);
}

uint32_t evidence_bench_count_removed_outputs(void) {
    uint32_t total = evidence_bench_outputs();
    uint32_t matched = 0;
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_evkit.bench, index, &head, &payload) && head.kind == WORK_FRAME_REMOVED) {
            matched += 1u;
        }
    }
    return matched;
}

bool evidence_bench_get_removed_output(uint32_t match_index, work_frame_removed *out) {
    uint32_t total = evidence_bench_outputs();
    uint32_t matched = 0;
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_evkit.bench, index, &head, &payload) && head.kind == WORK_FRAME_REMOVED) {
            if (matched == match_index) {
                memcpy(out, payload, sizeof *out);
                return true;
            }
            matched += 1u;
        }
    }
    return false;
}

evtest_rc evidence_audit_step_started(uint32_t run_id, uint16_t step_index, uint8_t phase, int64_t time_us) {
    work_step_started event = {.run_id = run_id, .step_index = step_index, .step_kind = WORK_STEP_MOVE,
                              .phase = phase, .attempt = 1};
    return evidence_bench_step_raw(WORK_STEP_STARTED, &event, sizeof event, time_us);
}

evtest_rc evidence_audit_step_ended(uint32_t run_id, uint16_t step_index, int64_t time_us) {
    work_step_ended event = {.run_id = run_id, .step_index = step_index, .result = WORK_STEP_RES_OK,
                             .stop_reason = WORK_STOP_NONE};
    return evidence_bench_step_raw(WORK_STEP_ENDED, &event, sizeof event, time_us);
}

evtest_rc evidence_audit_verify_replied(const evidence_audit_replied_args *args) {
    work_verify_replied event = {0};
    evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, args->hash_seed);
    event.run_id = args->run_id;
    event.step_index = args->step_index;
    event.question_code = WORK_QID_SESSION_ALIVE;
    event.answer_code = WORK_VERIFY_YES;
    event.question_kind = args->question_kind;
    return evidence_bench_step_raw(WORK_VERIFY_REPLIED, &event, sizeof event, args->time_us);
}

evtest_rc evidence_audit_readback_started(uint32_t run_id, int64_t time_us) {
    work_readback_started event = {.run_id = run_id, .try_index = 1, .max_tries = 3,
                                   .trigger = WORK_RB_TRIGGER_SUBMIT};
    return evidence_bench_step_raw(WORK_READBACK_STARTED, &event, sizeof event, time_us);
}

evtest_rc evidence_audit_readback_ended(uint32_t run_id, int64_t time_us) {
    work_readback_ended event = {.run_id = run_id, .result = WORK_RB_RES_LIVE, .next_action = WORK_NEXT_NONE,
                                 .stop_reason = WORK_STOP_NONE};
    return evidence_bench_step_raw(WORK_READBACK_ENDED, &event, sizeof event, time_us);
}

evtest_rc evidence_audit_frame_removed(const evidence_audit_removed_args *args) {
    work_frame_removed event = {.removed_time_us = args->removed_time_us, .run_id = args->run_id,
                                .step_index = args->step_index, .retention_class = args->retention_class};
    evidence_bench_fill(event.frame_hash, WORK_HASH_BYTES, args->hash_seed);
    return evidence_bench_step_raw(WORK_FRAME_REMOVED, &event, sizeof event, args->time_us);
}
