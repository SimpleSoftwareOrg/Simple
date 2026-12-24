#include <string.h>

#include "systems/desk/work/site_rest/tests/site_rest_bench.h"

enum {
    SITE_REST_BENCH_AREA_BYTES = 2097152,
    SITE_REST_BENCH_STEP_BYTES = 65536,
    SITE_REST_BENCH_JOURNAL_BYTES = 2097152,
    SITE_REST_BENCH_SYSTEM = 1
};

static _Alignas(8) unsigned char site_rest_area[SITE_REST_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char site_rest_journal[SITE_REST_BENCH_JOURNAL_BYTES];
static site_rest_state site_rest_storage;
static evtest_kit site_rest_evkit;

static const ev_entry *const site_rest_foreign_entries[] = {
    &clock_tick_entry,
};

static const ev_catalog site_rest_foreign = {
    .name = "desk.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = site_rest_foreign_entries,
    .entry_count = 1,
};

static const ev_bind site_rest_binds[] = {
    {0, SITE_REST_BENCH_FOREIGN_CLOCK_TICK},
};

static const ev_instance site_rest_instances[] = {
    {.module = &site_rest_module, .state = &site_rest_storage, .state_bytes = sizeof site_rest_storage,
     .binds = site_rest_binds, .bind_count = 1},
};

static const ev_subsystem site_rest_subsystem = {
    .name = "work",
    .catalog = &work_catalog,
    .instances = site_rest_instances,
    .instance_count = 1,
};

static const ev_kind_ref site_rest_inputs[] = {
    {WORK_RUN_WANTED, &work_run_wanted_entry},
    {WORK_RUN_STARTED, &work_run_started_entry},
    {WORK_RUN_ENDED, &work_run_ended_entry},
    {WORK_READBACK_ENDED, &work_readback_ended_entry},
    {WORK_TICK, &work_tick_entry},
    {WORK_SITE_REST_SET, &work_site_rest_set_entry},
    {WORK_SITE_HOURS_SET, &work_site_hours_set_entry},
    {WORK_PERSON_NEEDED, &work_person_needed_entry},
    {WORK_SITE_CLEARED, &work_site_cleared_entry},
    {WORK_SITE_ENABLED_SET, &work_site_enabled_set_entry},
    {WORK_SITE_RESTED, &work_site_rested_entry},
    {WORK_SITE_LOOKING_SET, &work_site_looking_set_entry},
    {SITE_REST_BENCH_FOREIGN_CLOCK_TICK, &clock_tick_entry},
};

bool site_rest_bench_open(void) {
    evtest_config config = {.system_name = "desk", .subsystem = &site_rest_subsystem,
                            .foreign = &site_rest_foreign,
                            .module = "work.site_rest", .area = site_rest_area,
                            .area_bytes = sizeof site_rest_area,
                            .system_number = SITE_REST_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = site_rest_journal, .journal_bytes = sizeof site_rest_journal,
                               .step_bytes = SITE_REST_BENCH_STEP_BYTES, .inputs = site_rest_inputs,
                               .input_count = sizeof site_rest_inputs / sizeof site_rest_inputs[0]};
    memset(&site_rest_storage, 0, sizeof site_rest_storage);
    return evtest_kit_open(&site_rest_evkit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *site_rest_bench_kit(void) {
    return &site_rest_evkit;
}

const site_rest_state *site_rest_bench_state(void) {
    return &site_rest_storage;
}

bool site_rest_bench_preset(const site_rest_state *state) {
    return evtest_kit_preset(&site_rest_evkit, "work.site_rest", state, sizeof *state) == EVTEST_OK;
}

void site_rest_bench_key(uint8_t dest[WORK_HASH_BYTES], uint8_t seed) {
    site_rest_site_key(seed, dest);
}

int64_t site_rest_bench_time_us(int64_t offset_sec) {
    return ((int64_t)SITE_REST_BENCH_BASE_SEC + offset_sec) * (int64_t)SITE_REST_BENCH_USEC;
}

evtest_rc site_rest_bench_step_raw(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = time_us, .stored = true};
    return evtest_kit_step(&site_rest_evkit, &event);
}

evtest_rc site_rest_bench_set_rest(uint32_t warn_s, uint32_t other_s, uint32_t gap_s, int64_t time_us) {
    work_site_rest_set event = {.warning_rest_s = warn_s, .other_rest_s = other_s, .run_gap_s = gap_s};
    return site_rest_bench_step_raw(WORK_SITE_REST_SET, &event, sizeof event, time_us);
}

evtest_rc site_rest_bench_set_hours(uint16_t start_min, uint16_t end_min, uint8_t enabled, int64_t time_us) {
    work_site_hours_set event = {.start_min_utc = start_min, .end_min_utc = end_min, .enabled = enabled};
    return site_rest_bench_step_raw(WORK_SITE_HOURS_SET, &event, sizeof event, time_us);
}

evtest_rc site_rest_bench_run_wanted(uint8_t site_seed, int64_t time_us) {
    work_run_wanted event = {0};
    memset(event.playbook_hash, site_seed, WORK_HASH_BYTES);
    event.site_id = site_seed;
    return site_rest_bench_step_raw(WORK_RUN_WANTED, &event, sizeof event, time_us);
}

evtest_rc site_rest_bench_run_started(uint32_t run_id, uint8_t site_seed, int64_t time_us) {
    work_run_started event = {0};
    memset(event.playbook_hash, site_seed, WORK_HASH_BYTES);
    event.run_id = run_id;
    event.step_count = 1;
    event.site_id = site_seed;
    return site_rest_bench_step_raw(WORK_RUN_STARTED, &event, sizeof event, time_us);
}

evtest_rc site_rest_bench_run_ended(uint32_t run_id, uint8_t result, uint8_t stop_reason, uint8_t next_action) {
    work_run_ended event = {.run_id = run_id, .result = result, .stop_reason = stop_reason,
                            .next_action = next_action};
    return site_rest_bench_step_raw(WORK_RUN_ENDED, &event, sizeof event, site_rest_bench_time_us(0));
}

evtest_rc site_rest_bench_run_ended_at(uint32_t run_id, uint8_t result, uint8_t stop_reason, int64_t time_us) {
    uint8_t next_action = WORK_NEXT_PERSON;
    work_run_ended event;
    if (result == WORK_RESULT_DONE) next_action = WORK_NEXT_NONE;
    if (result == WORK_RESULT_UNKNOWN) next_action = WORK_NEXT_READBACK;
    event = (work_run_ended){.run_id = run_id, .result = result, .stop_reason = stop_reason,
                             .next_action = next_action};
    return site_rest_bench_step_raw(WORK_RUN_ENDED, &event, sizeof event, time_us);
}

evtest_rc site_rest_bench_readback_ended(uint32_t run_id, uint8_t stop_reason, uint8_t next_action, int64_t time_us) {
    work_readback_ended event = {.run_id = run_id, .result = WORK_RB_RES_UNKNOWN,
                                 .next_action = next_action, .stop_reason = stop_reason};
    return site_rest_bench_step_raw(WORK_READBACK_ENDED, &event, sizeof event, time_us);
}

evtest_rc site_rest_bench_clear(uint8_t site_seed, uint32_t person_id, uint8_t stop_reason, int64_t time_us) {
    work_site_cleared event = {.cleared_time_us = time_us, .person_id = person_id, .stop_reason = stop_reason};
    site_rest_bench_key(event.site_key, site_seed);
    return site_rest_bench_step_raw(WORK_SITE_CLEARED, &event, sizeof event, time_us);
}

evtest_rc site_rest_bench_set_enabled(uint8_t site_seed, uint8_t enabled, int64_t time_us) {
    work_site_enabled_set event = {.changed_time_us = time_us, .person_id = 1u, .enabled = enabled};
    site_rest_bench_key(event.site_key, site_seed);
    return site_rest_bench_step_raw(WORK_SITE_ENABLED_SET, &event, sizeof event, time_us);
}

evtest_rc site_rest_bench_rest_site(uint8_t site_seed, uint32_t minutes, int64_t time_us) {
    int64_t span_us = (int64_t)minutes * 60 * (int64_t)SITE_REST_BENCH_USEC;
    work_site_rested event = {.rest_until_us = time_us + span_us, .requested_time_us = time_us, .person_id = 1u};
    site_rest_bench_key(event.site_key, site_seed);
    return site_rest_bench_step_raw(WORK_SITE_RESTED, &event, sizeof event, time_us);
}

evtest_rc site_rest_bench_tick(int64_t time_us) {
    work_tick event = {.count = 1};
    return site_rest_bench_step_raw(WORK_TICK, &event, sizeof event, time_us);
}

evtest_rc site_rest_bench_clock_tick(int64_t time_us) {
    clock_tick event = {.missed = 0u};
    return site_rest_bench_step_raw(SITE_REST_BENCH_FOREIGN_CLOCK_TICK, &event, sizeof event, time_us);
}

uint32_t site_rest_bench_count_kind(uint16_t kind) {
    uint32_t total = evtest_output_count(&site_rest_evkit.bench);
    uint32_t matched = 0;
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&site_rest_evkit.bench, index, &head, &payload) && head.kind == kind) {
            matched += 1u;
        }
    }
    return matched;
}

static bool site_rest_bench_find_kind(uint16_t kind, uint32_t match_index,
                                      const unsigned char **out_payload, uint32_t expected_len) {
    uint32_t total = evtest_output_count(&site_rest_evkit.bench);
    uint32_t matched = 0;
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&site_rest_evkit.bench, index, &head, &payload) && head.kind == kind) {
            if (matched == match_index && head.len >= expected_len) {
                *out_payload = payload;
                return true;
            }
            matched += 1u;
        }
    }
    return false;
}

bool site_rest_bench_get_person_needed(uint32_t match_index, work_person_needed *out) {
    const unsigned char *payload = NULL;
    if (!site_rest_bench_find_kind(WORK_PERSON_NEEDED, match_index, &payload, sizeof *out)) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

bool site_rest_bench_get_clear_refused(uint32_t match_index, work_site_clear_refused *out) {
    const unsigned char *payload = NULL;
    if (!site_rest_bench_find_kind(WORK_SITE_CLEAR_REFUSED, match_index, &payload, sizeof *out)) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

bool site_rest_bench_get_start_refused(uint32_t match_index, work_site_start_refused *out) {
    const unsigned char *payload = NULL;
    if (!site_rest_bench_find_kind(WORK_SITE_START_REFUSED, match_index, &payload, sizeof *out)) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}
