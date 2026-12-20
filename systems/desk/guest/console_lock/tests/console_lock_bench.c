#include <string.h>

#include "systems/desk/guest/console_lock/tests/console_lock_bench.h"

enum {
    CLK_BENCH_AREA_BYTES = 65536,
    CLK_BENCH_STEP_BYTES = 16384,
    CLK_BENCH_JOURNAL_BYTES = 262144,
    CLK_BENCH_SYSTEM = 1
};

static _Alignas(8) unsigned char clk_bench_area[CLK_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char clk_bench_journal[CLK_BENCH_JOURNAL_BYTES];
static console_lock_state clk_bench_storage;
static evtest_kit clk_bench_evkit;
static const int64_t clk_bench_time_us = INT64_C(1700000000000000);

static const ev_instance clk_bench_instances[] = {
    {.module = &console_lock_module, .state = &clk_bench_storage, .state_bytes = sizeof clk_bench_storage},
};

static const ev_subsystem clk_bench_subsystem = {
    .name = "guest",
    .catalog = &guest_catalog,
    .instances = clk_bench_instances,
    .instance_count = 1,
};

static const ev_kind_ref clk_bench_inputs[] = {
    {GUEST_CONSOLE_PROBED, &guest_console_probed_entry},
    {GUEST_CONSOLE_TICK, &guest_console_tick_entry},
    {GUEST_CLOCK_TICK, &clock_tick_entry},
    {GUEST_CONSOLE_SETTINGS_SET, &guest_console_settings_set_entry},
    {GUEST_CONSOLE_LANDMARK_SET, &guest_console_landmark_set_entry},
    {GUEST_CONSOLE_LANDMARK_CHECKED, &guest_console_landmark_checked_entry},
};

bool clk_bench_open(void) {
    evtest_config config = {
        .system_name = "desk",
        .subsystem = &clk_bench_subsystem,
        .module = "guest.console_lock",
        .area = clk_bench_area,
        .area_bytes = sizeof clk_bench_area,
        .system_number = CLK_BENCH_SYSTEM,
    };
    evtest_kit_config extra = {
        .journal = clk_bench_journal,
        .journal_bytes = sizeof clk_bench_journal,
        .step_bytes = CLK_BENCH_STEP_BYTES,
        .inputs = clk_bench_inputs,
        .input_count = sizeof clk_bench_inputs / sizeof clk_bench_inputs[0],
    };
    memset(&clk_bench_storage, 0, sizeof clk_bench_storage);
    return evtest_kit_open(&clk_bench_evkit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *clk_bench_kit(void) {
    return &clk_bench_evkit;
}

const console_lock_state *clk_bench_state(void) {
    return &clk_bench_storage;
}

bool clk_bench_preset(const console_lock_state *state) {
    return evtest_kit_preset(&clk_bench_evkit, "guest.console_lock", state, sizeof *state) == EVTEST_OK;
}

evtest_rc clk_bench_step_raw(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = clk_bench_time_us, .stored = true};
    return evtest_kit_step(&clk_bench_evkit, &event);
}

evtest_rc clk_bench_probe(int64_t time_us, uint8_t status) {
    guest_console_probed event = {.probe_time_us = time_us, .status = status, .reserved = {0}};
    return clk_bench_step_raw(GUEST_CONSOLE_PROBED, &event, sizeof event);
}

evtest_rc clk_bench_tick(uint32_t missed) {
    guest_console_tick event = {.missed = missed, .reserved = {0}};
    return clk_bench_step_raw(GUEST_CONSOLE_TICK, &event, sizeof event);
}

evtest_rc clk_bench_ticks(uint32_t count) {
    for (uint32_t step = 0; step < count; step++) {
        evtest_rc result = clk_bench_tick(0u);
        if (result != EVTEST_OK) return result;
    }
    return EVTEST_OK;
}

evtest_rc clk_bench_settings(uint32_t probe_limit, uint32_t rest_ticks) {
    guest_console_settings_set event = {
        .probe_limit_ticks = probe_limit,
        .rest_ticks = rest_ticks,
        .reserved = {0},
    };
    return clk_bench_step_raw(GUEST_CONSOLE_SETTINGS_SET, &event, sizeof event);
}

evtest_rc clk_bench_landmark_set(uint16_t site_id, uint32_t code, uint8_t hash_seed) {
    guest_console_landmark_set event = {0};
    clk_bench_fill_hash(event.playbook_hash, hash_seed);
    event.landmark_code = code;
    event.site_id = site_id;
    return clk_bench_step_raw(GUEST_CONSOLE_LANDMARK_SET, &event, sizeof event);
}

evtest_rc clk_bench_landmark_checked(uint64_t check_id, uint16_t site_id, uint8_t passed) {
    guest_console_landmark_checked event = {
        .check_id = check_id,
        .site_id = site_id,
        .passed = passed,
        .reserved = {0},
    };
    return clk_bench_step_raw(GUEST_CONSOLE_LANDMARK_CHECKED, &event, sizeof event);
}

evtest_rc clk_bench_restart(uint64_t starts) {
    if (evtest_kit_refold(&clk_bench_evkit) != EVTEST_OK) return EVTEST_OUTPUT;
    return evtest_kit_start(&clk_bench_evkit, starts, clk_bench_time_us);
}

uint32_t clk_bench_outputs(void) {
    return evtest_output_count(&clk_bench_evkit.bench);
}

uint16_t clk_bench_out_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&clk_bench_evkit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

const unsigned char *clk_bench_out_payload(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&clk_bench_evkit.bench, index, &head, &payload)) return NULL;
    return payload;
}

bool clk_bench_out_wanted(guest_console_landmark_wanted *out_wanted) {
    uint32_t count = clk_bench_outputs();
    for (uint32_t index = 0; index < count; index++) {
        if (clk_bench_out_kind(index) == GUEST_CONSOLE_LANDMARK_WANTED) {
            memcpy(out_wanted, clk_bench_out_payload(index), sizeof *out_wanted);
            return true;
        }
    }
    return false;
}

bool clk_bench_out_stop(guest_console_stop_requested *out_stop) {
    uint32_t count = clk_bench_outputs();
    for (uint32_t index = 0; index < count; index++) {
        if (clk_bench_out_kind(index) == GUEST_CONSOLE_STOP_REQUESTED) {
            memcpy(out_stop, clk_bench_out_payload(index), sizeof *out_stop);
            return true;
        }
    }
    return false;
}

bool clk_bench_has_output_kind(uint16_t kind) {
    uint32_t count = clk_bench_outputs();
    for (uint32_t index = 0; index < count; index++) {
        if (clk_bench_out_kind(index) == kind) return true;
    }
    return false;
}

void clk_bench_fill_hash(uint8_t *hash, uint8_t seed) {
    for (uint32_t index = 0; index < 32u; index++) {
        uint32_t byte = ((uint32_t)seed + index) & 0xFFu;
        memcpy(&hash[index], &byte, 1u);
    }
}
