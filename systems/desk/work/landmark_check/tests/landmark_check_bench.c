#include <string.h>

#include "systems/desk/work/landmark_check/tests/landmark_check_bench.h"

enum {
    LANDMARK_CHECK_BENCH_AREA_BYTES = 262144,
    LANDMARK_CHECK_BENCH_STEP_BYTES = 65536,
    LANDMARK_CHECK_BENCH_JOURNAL_BYTES = 524288,
    LANDMARK_CHECK_BENCH_SYSTEM = 1
};

static _Alignas(8) unsigned char landmark_check_bench_area[LANDMARK_CHECK_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char landmark_check_bench_journal[LANDMARK_CHECK_BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char landmark_check_bench_pack[8192];
static landmark_check_state landmark_check_bench_storage;
static evtest_kit landmark_check_bench_evkit;

static const ev_entry *const landmark_check_bench_foreign_entries[] = {
    &clock_tick_entry,
    &clock_wake_entry,
    &guest_console_unlocked_entry,
};

static const ev_catalog landmark_check_bench_foreign = {
    .name = "desk.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = landmark_check_bench_foreign_entries,
    .entry_count = sizeof landmark_check_bench_foreign_entries / sizeof landmark_check_bench_foreign_entries[0],
};

static const ev_bind landmark_check_bench_binds[] = {
    {0, LANDMARK_CHECK_BENCH_FOREIGN_TICK},
    {1, LANDMARK_CHECK_BENCH_FOREIGN_WAKE},
    {2, LANDMARK_CHECK_BENCH_FOREIGN_UNLOCK},
};

static const ev_instance landmark_check_bench_instances[] = {
    {.module = &landmark_check_module, .state = &landmark_check_bench_storage,
     .state_bytes = sizeof landmark_check_bench_storage,
     .binds = landmark_check_bench_binds,
     .bind_count = sizeof landmark_check_bench_binds / sizeof landmark_check_bench_binds[0]},
};

static const ev_subsystem landmark_check_bench_subsystem = {
    .name = "work",
    .catalog = &work_catalog,
    .instances = landmark_check_bench_instances,
    .instance_count = 1,
};

static const ev_kind_ref landmark_check_bench_inputs[] = {
    {WORK_PLAYBOOK_LOADED, &work_playbook_loaded_entry},
    {WORK_GUEST_LANDMARK_WANTED, &work_guest_landmark_wanted_entry},
    {WORK_GUEST_SCREEN_FRAME, &work_guest_screen_frame_entry},
    {WORK_GUEST_SCREEN_REFUSED, &work_guest_screen_refused_entry},
    {WORK_VERIFY_REPLIED, &work_verify_replied_entry},
    {WORK_VERIFY_TIMEOUT_SET, &work_verify_timeout_set_entry},
    {WORK_RUN_STARTED, &work_run_started_entry},
    {WORK_RUN_ENDED, &work_run_ended_entry},
    {WORK_GUEST_CONSOLE_LOCKED, &work_guest_console_locked_entry},
    {WORK_TICK, &work_tick_entry},
    {LANDMARK_CHECK_BENCH_FOREIGN_TICK, &clock_tick_entry},
    {LANDMARK_CHECK_BENCH_FOREIGN_WAKE, &clock_wake_entry},
    {LANDMARK_CHECK_BENCH_FOREIGN_UNLOCK, &guest_console_unlocked_entry},
};

bool landmark_check_bench_open(void) {
    evtest_config config = {.system_name = "desk", .subsystem = &landmark_check_bench_subsystem,
                            .foreign = &landmark_check_bench_foreign,
                            .module = "work.landmark_check", .area = landmark_check_bench_area,
                            .area_bytes = sizeof landmark_check_bench_area,
                            .system_number = LANDMARK_CHECK_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = landmark_check_bench_journal,
                               .journal_bytes = sizeof landmark_check_bench_journal,
                               .step_bytes = LANDMARK_CHECK_BENCH_STEP_BYTES,
                               .inputs = landmark_check_bench_inputs,
                               .input_count = sizeof landmark_check_bench_inputs / sizeof landmark_check_bench_inputs[0]};
    memset(&landmark_check_bench_storage, 0, sizeof landmark_check_bench_storage);
    return evtest_kit_open(&landmark_check_bench_evkit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *landmark_check_bench_kit(void) {
    return &landmark_check_bench_evkit;
}

const landmark_check_state *landmark_check_bench_state(void) {
    return &landmark_check_bench_storage;
}

bool landmark_check_bench_preset(const landmark_check_state *state) {
    return evtest_kit_preset(&landmark_check_bench_evkit, "work.landmark_check", state, sizeof *state) == EVTEST_OK;
}

void landmark_check_bench_fill(uint8_t *dest, uint32_t count, uint8_t seed) {
    uint8_t value = seed;
    for (uint32_t index = 0u; index < count; index++) {
        memcpy(&dest[index], &value, 1u);
        value++;
    }
}

evtest_rc landmark_check_bench_step_raw(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = INT64_C(1700000000000000),
                          .stored = true};
    return evtest_kit_step(&landmark_check_bench_evkit, &event);
}

evtest_rc landmark_check_bench_load_playbook(uint8_t hash_seed, uint8_t has_landmark) {
    work_playbook_loaded header = {0};
    work_step step;
    memset(&step, 0, sizeof step);
    step.kind = WORK_STEP_WAIT;
    step.cap_ticks = 10u;
    if (has_landmark != 0u) {
        step.flags = WORK_STEP_FLAG_LANDMARK;
        step.question_code = WORK_QID_SESSION_ALIVE;
    }
    landmark_check_bench_fill(header.playbook_hash, WORK_HASH_BYTES, hash_seed);
    header.wait_budget_ticks = 100u;
    header.step_cap = 16u;
    header.step_count = 1u;
    header.gate_step = 0u;
    memcpy(landmark_check_bench_pack, &header, sizeof header);
    memcpy(landmark_check_bench_pack + sizeof header, &step, sizeof step);
    return landmark_check_bench_step_raw(WORK_PLAYBOOK_LOADED, landmark_check_bench_pack,
                                         WORK_PLAYBOOK_LOADED_BYTES + WORK_STEP_BYTES);
}

evtest_rc landmark_check_bench_request(uint64_t check_id, uint16_t site_id, uint8_t hash_seed, uint32_t code) {
    work_guest_landmark_wanted event = {0};
    event.check_id = check_id;
    event.site_id = site_id;
    event.landmark_code = code;
    landmark_check_bench_fill(event.playbook_hash, WORK_HASH_BYTES, hash_seed);
    return landmark_check_bench_step_raw(WORK_GUEST_LANDMARK_WANTED, &event, sizeof event);
}

evtest_rc landmark_check_bench_frame(uint32_t step_num, uint8_t hash_seed) {
    work_guest_screen_frame event = {0};
    event.frame_seq = 1u;
    event.step_num = step_num;
    event.byte_len = 1024u;
    event.width = 1280u;
    event.height = 800u;
    event.short_lived = 1u;
    landmark_check_bench_fill(event.hash, WORK_HASH_BYTES, hash_seed);
    return landmark_check_bench_step_raw(WORK_GUEST_SCREEN_FRAME, &event, sizeof event);
}

evtest_rc landmark_check_bench_screen_refused(uint16_t reason) {
    work_guest_screen_refused event = {.reason = reason};
    return landmark_check_bench_step_raw(WORK_GUEST_SCREEN_REFUSED, &event, sizeof event);
}

evtest_rc landmark_check_bench_reply(uint8_t question_kind, uint8_t question_code, uint8_t answer_code,
                                     uint8_t hash_seed) {
    work_verify_replied event = {0};
    event.run_id = WORK_LANDMARK_RUN_ID;
    event.step_index = WORK_LANDMARK_STEP_INDEX;
    event.question_code = question_code;
    event.answer_code = answer_code;
    event.question_kind = question_kind;
    landmark_check_bench_fill(event.frame_hash, WORK_HASH_BYTES, hash_seed);
    return landmark_check_bench_step_raw(WORK_VERIFY_REPLIED, &event, sizeof event);
}

evtest_rc landmark_check_bench_timeout_set(uint32_t ticks) {
    work_verify_timeout_set event = {.timeout_ticks = ticks};
    return landmark_check_bench_step_raw(WORK_VERIFY_TIMEOUT_SET, &event, sizeof event);
}

evtest_rc landmark_check_bench_clock_tick(uint32_t missed) {
    clock_tick event = {.missed = missed};
    return landmark_check_bench_step_raw(LANDMARK_CHECK_BENCH_FOREIGN_TICK, &event, sizeof event);
}

evtest_rc landmark_check_bench_work_tick(uint32_t count) {
    work_tick event = {.count = count};
    return landmark_check_bench_step_raw(WORK_TICK, &event, sizeof event);
}

evtest_rc landmark_check_bench_lock(void) {
    work_guest_console_locked event = {{0}};
    return landmark_check_bench_step_raw(WORK_GUEST_CONSOLE_LOCKED, &event, sizeof event);
}

evtest_rc landmark_check_bench_unlock(void) {
    guest_console_unlocked event = {{0}};
    return landmark_check_bench_step_raw(LANDMARK_CHECK_BENCH_FOREIGN_UNLOCK, &event, sizeof event);
}

evtest_rc landmark_check_bench_run_started(uint32_t run_id) {
    work_run_started event = {0};
    event.run_id = run_id;
    event.step_count = 1u;
    return landmark_check_bench_step_raw(WORK_RUN_STARTED, &event, sizeof event);
}

evtest_rc landmark_check_bench_run_ended(uint32_t run_id, uint8_t result) {
    work_run_ended event = {.run_id = run_id, .result = result};
    return landmark_check_bench_step_raw(WORK_RUN_ENDED, &event, sizeof event);
}

uint32_t landmark_check_bench_outputs(void) {
    return evtest_output_count(&landmark_check_bench_evkit.bench);
}

uint32_t landmark_check_bench_count(uint16_t kind) {
    uint32_t total = landmark_check_bench_outputs();
    uint32_t matched = 0u;
    for (uint32_t index = 0u; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&landmark_check_bench_evkit.bench, index, &head, &payload) && head.kind == kind) {
            matched += 1u;
        }
    }
    return matched;
}

static bool landmark_check_bench_find(uint16_t kind, uint32_t match_index,
                                      const unsigned char **out_payload, uint32_t expected_len) {
    uint32_t total = landmark_check_bench_outputs();
    uint32_t matched = 0u;
    for (uint32_t index = 0u; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&landmark_check_bench_evkit.bench, index, &head, &payload) && head.kind == kind) {
            if (matched == match_index && head.len == expected_len) {
                *out_payload = payload;
                return true;
            }
            matched += 1u;
        }
    }
    return false;
}

bool landmark_check_bench_get_checked(uint32_t match_index, work_guest_landmark_checked *out) {
    const unsigned char *payload = NULL;
    if (out == NULL || !landmark_check_bench_find(WORK_GUEST_LANDMARK_CHECKED, match_index, &payload, sizeof *out)) {
        return false;
    }
    memcpy(out, payload, sizeof *out);
    return true;
}

bool landmark_check_bench_get_wanted(uint32_t match_index, work_guest_screen_wanted *out) {
    const unsigned char *payload = NULL;
    if (out == NULL || !landmark_check_bench_find(WORK_GUEST_SCREEN_WANTED, match_index, &payload, sizeof *out)) {
        return false;
    }
    memcpy(out, payload, sizeof *out);
    return true;
}

bool landmark_check_bench_get_asked(uint32_t match_index, work_verify_asked *out) {
    const unsigned char *payload = NULL;
    if (out == NULL || !landmark_check_bench_find(WORK_VERIFY_ASKED, match_index, &payload, sizeof *out)) {
        return false;
    }
    memcpy(out, payload, sizeof *out);
    return true;
}
