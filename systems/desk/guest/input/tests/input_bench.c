#include <string.h>

#include "systems/desk/guest/input/tests/input_bench.h"

enum {
    BENCH_AREA_BYTES = 65536,
    BENCH_STEP_BYTES = 16384,
    BENCH_JOURNAL_BYTES = 262144,
    BENCH_SYSTEM = 1,
    BENCH_TYPE_BUF = 2064
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static input_state bench_storage;
static unsigned char bench_type_buf[BENCH_TYPE_BUF];
static evtest_kit bench_evkit;
static int64_t bench_time_us = INT64_C(1700000000000000);

static const ev_instance bench_instances[] = {
    {.module = &input_module, .state = &bench_storage, .state_bytes = sizeof bench_storage},
};

static const ev_subsystem bench_subsystem = {
    .name = "guest",
    .catalog = &guest_catalog,
    .instances = bench_instances,
    .instance_count = 1,
};

static const ev_kind_ref bench_inputs[] = {
    {GUEST_INPUT_MOVE_WANTED, &guest_input_move_wanted_entry},
    {GUEST_INPUT_CLICK_WANTED, &guest_input_click_wanted_entry},
    {GUEST_INPUT_TYPE_WANTED, &guest_input_type_wanted_entry},
    {GUEST_INPUT_BLOB_TYPE_WANTED, &guest_input_blob_type_wanted_entry},
    {GUEST_INPUT_KEY_WANTED, &guest_input_key_wanted_entry},
    {GUEST_INPUT_SENT, &guest_input_sent_entry},
    {GUEST_INPUT_FAILED, &guest_input_failed_entry},
    {GUEST_INPUT_CAPS_SET, &guest_input_caps_set_entry},
    {GUEST_INPUT_SEED_SET, &guest_input_seed_set_entry},
    {GUEST_INPUT_FRAME_SET, &guest_input_frame_set_entry},
    {GUEST_INPUT_RUN_STARTED, &guest_input_run_started_entry},
    {GUEST_INPUT_END_WANTED, &guest_input_end_wanted_entry},
    {GUEST_CONSOLE_LOCKED, &guest_console_locked_entry},
    {GUEST_CONSOLE_UNLOCKED, &guest_console_unlocked_entry},
    {GUEST_MONITOR_DOWN, &guest_monitor_down_entry},
};

bool input_bench_open(void) {
    evtest_config config = {
        .system_name = "desk",
        .subsystem = &bench_subsystem,
        .module = "guest.input",
        .area = bench_area,
        .area_bytes = sizeof bench_area,
        .system_number = BENCH_SYSTEM,
    };
    evtest_kit_config extra = {
        .journal = bench_journal,
        .journal_bytes = sizeof bench_journal,
        .step_bytes = BENCH_STEP_BYTES,
        .inputs = bench_inputs,
        .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
    };
    bench_time_us = bench_base_time_us;
    memset(&bench_storage, 0, sizeof bench_storage);
    return evtest_kit_open(&bench_evkit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *input_bench_kit(void) {
    return &bench_evkit;
}

const input_state *bench_state(void) {
    return &bench_storage;
}

void input_bench_set_time(int64_t time_us) {
    bench_time_us = time_us;
}

bool input_bench_preset(const input_state *state) {
    return evtest_kit_preset(&bench_evkit, "guest.input", state, sizeof *state) == EVTEST_OK;
}

evtest_rc bench_step_raw(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_time_us, .stored = true};
    return evtest_kit_step(&bench_evkit, &event);
}

evtest_rc bench_set_frame(uint32_t width, uint32_t height) {
    guest_input_frame_set event = {.width = width, .height = height};
    return bench_step_raw(GUEST_INPUT_FRAME_SET, &event, sizeof event);
}

evtest_rc bench_set_seed(uint64_t seed) {
    guest_input_seed_set event = {.seed = seed};
    return bench_step_raw(GUEST_INPUT_SEED_SET, &event, sizeof event);
}

evtest_rc bench_set_caps(uint32_t actions, uint32_t runs, uint32_t submits) {
    guest_input_caps_set event = {
        .actions_per_run = actions,
        .runs_per_day = runs,
        .submits_per_site_per_day = submits,
    };
    return bench_step_raw(GUEST_INPUT_CAPS_SET, &event, sizeof event);
}

evtest_rc bench_start_run(uint64_t run_id, uint16_t site_id) {
    guest_input_run_started event = {.run_id = run_id, .site_id = site_id};
    return bench_step_raw(GUEST_INPUT_RUN_STARTED, &event, sizeof event);
}

evtest_rc bench_move(uint32_t pos_x, uint32_t pos_y, uint16_t site_id) {
    guest_input_move_wanted event = {.pos_x = pos_x, .pos_y = pos_y, .site_id = site_id};
    return bench_step_raw(GUEST_INPUT_MOVE_WANTED, &event, sizeof event);
}

evtest_rc bench_click(uint32_t pos_x, uint32_t pos_y, uint8_t button, uint8_t flags) {
    guest_input_click_wanted event = {.pos_x = pos_x, .pos_y = pos_y, .button = button, .flags = flags};
    return bench_step_raw(GUEST_INPUT_CLICK_WANTED, &event, sizeof event);
}

evtest_rc bench_click_site(uint32_t pos_x, uint32_t pos_y, uint16_t site_id, uint8_t flags) {
    guest_input_click_wanted event = {.pos_x = pos_x, .pos_y = pos_y, .site_id = site_id,
                                      .button = GUEST_BTN_LEFT, .flags = flags};
    return bench_step_raw(GUEST_INPUT_CLICK_WANTED, &event, sizeof event);
}

evtest_rc bench_type(const unsigned char *bytes, uint16_t len) {
    guest_input_type_wanted event = {0};
    uint32_t fixed = sizeof event;
    uint32_t len_u32 = len;
    if (len_u32 > GUEST_TEXT_MAX) return EVTEST_INVALID;
    event.text_bytes = len;
    memset(bench_type_buf, 0, fixed + len_u32);
    memcpy(bench_type_buf, &event, fixed);
    if (len_u32 > 0) memcpy(bench_type_buf + fixed, bytes, len_u32);
    return bench_step_raw(GUEST_INPUT_TYPE_WANTED, bench_type_buf, fixed + len_u32);
}

evtest_rc bench_key(uint16_t key_code, uint8_t modifiers, uint8_t flags, uint16_t site_id) {
    guest_input_key_wanted event = {.key_code = key_code, .site_id = site_id,
                                    .modifiers = modifiers, .flags = flags};
    return bench_step_raw(GUEST_INPUT_KEY_WANTED, &event, sizeof event);
}

evtest_rc input_bench_sent(uint64_t request_id) {
    guest_input_sent event = {.request_id = request_id};
    return bench_step_raw(GUEST_INPUT_SENT, &event, sizeof event);
}

evtest_rc bench_failed(uint64_t request_id, uint32_t error_code) {
    guest_input_failed event = {.request_id = request_id, .error_code = error_code};
    return bench_step_raw(GUEST_INPUT_FAILED, &event, sizeof event);
}

evtest_rc input_audit_type_raw(const unsigned char *bytes, uint32_t tail_bytes, uint16_t declared_bytes) {
    guest_input_type_wanted event = {0};
    uint32_t fixed = sizeof event;
    if (tail_bytes > sizeof bench_type_buf - fixed) return EVTEST_INVALID;
    event.text_bytes = declared_bytes;
    memset(bench_type_buf, 0, fixed + tail_bytes);
    memcpy(bench_type_buf, &event, fixed);
    if (tail_bytes > 0 && bytes != NULL) memcpy(bench_type_buf + fixed, bytes, tail_bytes);
    return bench_step_raw(GUEST_INPUT_TYPE_WANTED, bench_type_buf, fixed + tail_bytes);
}

evtest_rc input_audit_blob_type(const guest_input_blob_type_wanted *event) {
    return bench_step_raw(GUEST_INPUT_BLOB_TYPE_WANTED, event, sizeof *event);
}

bool input_audit_single_refused(uint16_t reason, uint16_t detail) {
    guest_input_refused event;
    const unsigned char zeros[4] = {0, 0, 0, 0};
    if (input_bench_outputs() != 1) return false;
    if (bench_out_kind(0) != GUEST_INPUT_REFUSED) return false;
    memcpy(&event, bench_out_payload(0), sizeof event);
    if (event.reason != reason) return false;
    if (event.detail != detail) return false;
    return memcmp(event.reserved, zeros, sizeof zeros) == 0;
}

bool input_audit_state_equals(const input_state *saved) {
    return memcmp(bench_state(), saved, sizeof *saved) == 0;
}

uint32_t input_bench_outputs(void) {
    return evtest_output_count(&bench_evkit.bench);
}

uint16_t bench_out_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&bench_evkit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

const unsigned char *bench_out_payload(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&bench_evkit.bench, index, &head, &payload)) return NULL;
    return payload;
}

uint32_t bench_out_len(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&bench_evkit.bench, index, &head, &payload)) return 0;
    return head.len;
}

bool bench_out_refused(uint16_t reason) {
    guest_input_refused event;
    if (input_bench_outputs() != 1 || bench_out_kind(0) != GUEST_INPUT_REFUSED) return false;
    memcpy(&event, bench_out_payload(0), sizeof event);
    return event.reason == reason;
}

uint64_t bench_last_req_id(void) {
    return bench_storage.last_request_id;
}

void bench_record_output(bench_trace *trace) {
    uint32_t count = input_bench_outputs();
    for (uint32_t index = 0; index < count && trace->count < BENCH_TRACE_MAX; index++) {
        uint32_t len = bench_out_len(index);
        bench_record *slot = &trace->items[trace->count];
        if (len > BENCH_REC_BYTES) len = BENCH_REC_BYTES;
        memset(slot, 0, sizeof *slot);
        slot->kind = bench_out_kind(index);
        slot->len = len;
        memcpy(slot->bytes, bench_out_payload(index), len);
        trace->count += 1u;
    }
}

bool bench_drain_sent(bench_trace *trace) {
    uint32_t guard = 0;
    if (trace != NULL) bench_record_output(trace);
    while (bench_state()->active_kind != INPUT_ACTIVE_IDLE && guard < BENCH_TRACE_MAX) {
        if (input_bench_sent(bench_last_req_id()) != EVTEST_OK) return false;
        if (trace != NULL) bench_record_output(trace);
        guard += 1u;
    }
    return bench_state()->active_kind == INPUT_ACTIVE_IDLE;
}
