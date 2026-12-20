#include <string.h>

#include "systems/desk/guest/screen/tests/screen_bench.h"

enum {
    SCR_BENCH_AREA_BYTES = 65536,
    SCR_BENCH_STEP_BYTES = 16384,
    SCR_BENCH_JOURNAL_BYTES = 262144,
    SCR_BENCH_SYSTEM = 1
};

static _Alignas(8) unsigned char scr_bench_area[SCR_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char scr_bench_journal[SCR_BENCH_JOURNAL_BYTES];
static screen_state scr_bench_storage;
static evtest_kit scr_bench_evkit;
static const int64_t scr_bench_time_us = INT64_C(1700000000000000);

static const ev_instance scr_bench_instances[] = {
    {.module = &screen_module, .state = &scr_bench_storage, .state_bytes = sizeof scr_bench_storage},
};

static const ev_subsystem scr_bench_subsystem = {
    .name = "guest",
    .catalog = &guest_catalog,
    .instances = scr_bench_instances,
    .instance_count = 1,
};

static const ev_kind_ref scr_bench_inputs[] = {
    {GUEST_SCREEN_WANTED, &guest_screen_wanted_entry},
    {GUEST_SCREEN_CAPTURED, &guest_screen_captured_entry},
    {GUEST_SCREEN_FAILED, &guest_screen_failed_entry},
    {GUEST_SCREEN_SIZE_SET, &guest_screen_size_set_entry},
    {GUEST_CONSOLE_LOCKED, &guest_console_locked_entry},
    {GUEST_CONSOLE_UNLOCKED, &guest_console_unlocked_entry},
    {GUEST_INPUT_RUN_STARTED, &guest_input_run_started_entry},
};

bool scr_bench_open(void) {
    evtest_config config = {
        .system_name = "desk",
        .subsystem = &scr_bench_subsystem,
        .module = "guest.screen",
        .area = scr_bench_area,
        .area_bytes = sizeof scr_bench_area,
        .system_number = SCR_BENCH_SYSTEM,
    };
    evtest_kit_config extra = {
        .journal = scr_bench_journal,
        .journal_bytes = sizeof scr_bench_journal,
        .step_bytes = SCR_BENCH_STEP_BYTES,
        .inputs = scr_bench_inputs,
        .input_count = sizeof scr_bench_inputs / sizeof scr_bench_inputs[0],
    };
    memset(&scr_bench_storage, 0, sizeof scr_bench_storage);
    return evtest_kit_open(&scr_bench_evkit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *scr_bench_kit(void) {
    return &scr_bench_evkit;
}

const screen_state *scr_bench_state(void) {
    return &scr_bench_storage;
}

bool scr_bench_preset(const screen_state *state) {
    return evtest_kit_preset(&scr_bench_evkit, "guest.screen", state, sizeof *state) == EVTEST_OK;
}

evtest_rc scr_bench_step_raw(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = scr_bench_time_us, .stored = true};
    return evtest_kit_step(&scr_bench_evkit, &event);
}

evtest_rc scr_bench_set_size(uint32_t width, uint32_t height) {
    guest_screen_size_set event = {.width = width, .height = height};
    return scr_bench_step_raw(GUEST_SCREEN_SIZE_SET, &event, sizeof event);
}

evtest_rc scr_bench_lock(void) {
    guest_console_locked event = {{0}};
    return scr_bench_step_raw(GUEST_CONSOLE_LOCKED, &event, sizeof event);
}

evtest_rc scr_bench_unlock(void) {
    guest_console_unlocked event = {{0}};
    return scr_bench_step_raw(GUEST_CONSOLE_UNLOCKED, &event, sizeof event);
}

evtest_rc scr_bench_wanted(uint32_t step_num, uint8_t short_lived) {
    guest_screen_wanted event = {.step_num = step_num, .short_lived = short_lived};
    return scr_bench_step_raw(GUEST_SCREEN_WANTED, &event, sizeof event);
}

evtest_rc scr_bench_captured(const uint8_t *hash, uint32_t byte_len, uint32_t width, uint32_t height) {
    guest_screen_captured event = {0};
    memcpy(event.hash, hash, sizeof event.hash);
    event.byte_len = byte_len;
    event.width = width;
    event.height = height;
    return scr_bench_step_raw(GUEST_SCREEN_CAPTURED, &event, sizeof event);
}

evtest_rc scr_bench_failed(uint32_t reason) {
    guest_screen_failed event = {.reason = reason};
    return scr_bench_step_raw(GUEST_SCREEN_FAILED, &event, sizeof event);
}

evtest_rc scr_bench_start_run(uint64_t run_id, uint16_t site_id) {
    guest_input_run_started event = {.run_id = run_id, .site_id = site_id};
    return scr_bench_step_raw(GUEST_INPUT_RUN_STARTED, &event, sizeof event);
}

uint32_t scr_bench_outputs(void) {
    return evtest_output_count(&scr_bench_evkit.bench);
}

uint16_t scr_bench_out_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&scr_bench_evkit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

const unsigned char *scr_bench_out_payload(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&scr_bench_evkit.bench, index, &head, &payload)) return NULL;
    return payload;
}

uint32_t scr_bench_out_len(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&scr_bench_evkit.bench, index, &head, &payload)) return 0;
    return head.len;
}

bool scr_bench_out_refused(uint16_t reason) {
    guest_screen_refused event;
    if (scr_bench_outputs() != 1u || scr_bench_out_kind(0) != GUEST_SCREEN_REFUSED) return false;
    memcpy(&event, scr_bench_out_payload(0), sizeof event);
    return event.reason == reason;
}

bool scr_bench_out_refused_detail(uint16_t reason, uint16_t detail) {
    guest_screen_refused event;
    if (scr_bench_outputs() != 1u || scr_bench_out_kind(0) != GUEST_SCREEN_REFUSED) return false;
    memcpy(&event, scr_bench_out_payload(0), sizeof event);
    return event.reason == reason && event.detail == detail;
}

bool scr_bench_out_frame(guest_screen_frame *out_frame) {
    if (scr_bench_outputs() != 1u || scr_bench_out_kind(0) != GUEST_SCREEN_FRAME) return false;
    if (scr_bench_out_len(0) != sizeof *out_frame) return false;
    memcpy(out_frame, scr_bench_out_payload(0), sizeof *out_frame);
    return true;
}

void scr_bench_record_output(scr_bench_trace *trace) {
    uint32_t count = scr_bench_outputs();
    for (uint32_t index = 0; index < count && trace->count < SCR_BENCH_TRACE_MAX; index++) {
        uint32_t len = scr_bench_out_len(index);
        scr_bench_record *slot = &trace->items[trace->count];
        if (len > SCR_BENCH_REC_BYTES) len = SCR_BENCH_REC_BYTES;
        memset(slot, 0, sizeof *slot);
        slot->kind = scr_bench_out_kind(index);
        slot->len = len;
        memcpy(slot->bytes, scr_bench_out_payload(index), len);
        trace->count += 1u;
    }
}

void scr_bench_fill_hash(uint8_t *hash, uint8_t seed) {
    for (uint32_t index = 0; index < 32u; index++) {
        uint32_t byte = ((uint32_t)seed + index) & 0xFFu;
        memcpy(&hash[index], &byte, 1u);
    }
}
