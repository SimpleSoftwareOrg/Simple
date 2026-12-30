#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/desk/work/run/tests/run_bench.h"

enum {
    RUN_BENCH_AREA_BYTES = 131072,
    RUN_BENCH_STEP_BYTES = 32768,
    RUN_BENCH_JOURNAL_BYTES = 524288,
    RUN_BENCH_SYSTEM = 1,
    RUN_BENCH_SLOT_FIRST = 0
};

static _Alignas(8) unsigned char run_bench_area[RUN_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char run_bench_journal[RUN_BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char run_bench_pack_buf[8192];
static run_state run_bench_storage;
static evtest_kit run_bench_evkit;
static const int64_t run_bench_time_us = INT64_C(1700000000000000);
static uint8_t run_bench_pb_hash[WORK_HASH_BYTES];

static const ev_entry *const run_bench_foreign_entries[] = {
    &guest_console_unlocked_entry,
    &guest_monitor_up_entry,
    &clock_tick_entry,
    &clock_wake_entry,
};

static const ev_catalog run_bench_foreign = {
    .name = "desk.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = run_bench_foreign_entries,
    .entry_count = sizeof run_bench_foreign_entries / sizeof run_bench_foreign_entries[0],
};

static const ev_bind run_bench_binds[] = {
    {RUN_BENCH_SLOT_FIRST + 0, RUN_BENCH_FOREIGN_CLICK},
    {RUN_BENCH_SLOT_FIRST + 1, RUN_BENCH_FOREIGN_TYPE},
    {RUN_BENCH_SLOT_FIRST + 2, RUN_BENCH_FOREIGN_KEY},
    {RUN_BENCH_SLOT_FIRST + 3, RUN_BENCH_FOREIGN_SCREEN_WANTED},
    {RUN_BENCH_SLOT_FIRST + 4, RUN_BENCH_FOREIGN_INPUT_REFUSED},
    {RUN_BENCH_SLOT_FIRST + 5, RUN_BENCH_FOREIGN_SCREEN_FRAME},
    {RUN_BENCH_SLOT_FIRST + 6, RUN_BENCH_FOREIGN_SCREEN_REFUSED},
    {RUN_BENCH_SLOT_FIRST + 7, RUN_BENCH_FOREIGN_CONSOLE_LOCKED},
    {RUN_BENCH_SLOT_FIRST + 8, RUN_BENCH_FOREIGN_CONSOLE_UNLOCKED},
    {RUN_BENCH_SLOT_FIRST + 9, RUN_BENCH_FOREIGN_MOVE},
    {RUN_BENCH_SLOT_FIRST + 10, RUN_BENCH_FOREIGN_INPUT_DONE},
    {RUN_BENCH_SLOT_FIRST + 11, RUN_BENCH_FOREIGN_MONITOR_DOWN},
    {RUN_BENCH_SLOT_FIRST + 12, RUN_BENCH_FOREIGN_VM_EVENT},
    {RUN_BENCH_SLOT_FIRST + 13, RUN_BENCH_FOREIGN_MONITOR_UP},
    {RUN_BENCH_SLOT_FIRST + 14, RUN_BENCH_FOREIGN_CLOCK_TICK},
    {RUN_BENCH_SLOT_FIRST + 15, RUN_BENCH_FOREIGN_CLOCK_WAKE},
};

static const ev_instance run_bench_instances[] = {
    {.module = &run_module, .state = &run_bench_storage, .state_bytes = sizeof run_bench_storage,
     .binds = run_bench_binds, .bind_count = sizeof run_bench_binds / sizeof run_bench_binds[0]},
};

static const ev_subsystem run_bench_subsystem = {
    .name = "work",
    .catalog = &work_catalog,
    .instances = run_bench_instances,
    .instance_count = 1,
};

static const ev_kind_ref run_bench_inputs[] = {
    {WORK_CONTENT_BOUND, &work_content_bound_entry},
    {WORK_PLAYBOOK_LOADED, &work_playbook_loaded_entry},
    {WORK_PLAYBOOK_MODS_SET, &work_playbook_mods_set_entry},
    {WORK_SITE_START_ALLOWED, &work_site_start_allowed_entry},
    {WORK_TICK, &work_tick_entry},
    {WORK_VERIFY_ANSWERED, &work_verify_answered_entry},
    {WORK_VERIFY_REPLIED, &work_verify_replied_entry},
    {WORK_PREVIEW_ENDED, &work_preview_ended_entry},
    {WORK_READBACK_ENDED, &work_readback_ended_entry},
    {WORK_RUN_STOP_DETAIL, &work_run_stop_detail_entry},
    {WORK_GATE_OPENED, &work_gate_opened_entry},
    {WORK_GATE_REFUSED, &work_gate_refused_entry},
    {WORK_READBACK_WAIT_SET, &work_readback_wait_set_entry},
    {WORK_VERIFY_TIMEOUT_SET, &work_verify_timeout_set_entry},
    {WORK_RUN_STOP_WANTED, &work_run_stop_wanted_entry},
    {WORK_PAGE_PLAN_LOADED, &work_page_plan_loaded_entry},
    {WORK_PAGE_RUN_STARTED, &work_page_run_started_entry},
    {WORK_PAGE_RELEASE_WANTED, &work_page_release_wanted_entry},
    {WORK_PAGE_MOVED, &work_page_moved_entry},
    {WORK_RUN_STARTED, &work_run_started_entry},
    {WORK_RUN_ENDED, &work_run_ended_entry},
    {WORK_SITE_CLEARED, &work_site_cleared_entry},
    {RUN_BENCH_FOREIGN_INPUT_REFUSED, &work_guest_input_refused_entry},
    {RUN_BENCH_FOREIGN_SCREEN_FRAME, &work_guest_screen_frame_entry},
    {RUN_BENCH_FOREIGN_SCREEN_REFUSED, &work_guest_screen_refused_entry},
    {RUN_BENCH_FOREIGN_CONSOLE_LOCKED, &work_guest_console_locked_entry},
    {RUN_BENCH_FOREIGN_CONSOLE_UNLOCKED, &guest_console_unlocked_entry},
    {RUN_BENCH_FOREIGN_INPUT_DONE, &work_guest_input_done_entry},
    {RUN_BENCH_FOREIGN_MONITOR_DOWN, &work_guest_monitor_down_entry},
    {RUN_BENCH_FOREIGN_VM_EVENT, &work_guest_vm_event_entry},
    {RUN_BENCH_FOREIGN_MONITOR_UP, &guest_monitor_up_entry},
    {RUN_BENCH_FOREIGN_CLOCK_TICK, &clock_tick_entry},
};

bool run_bench_open(void) {
    evtest_config config = {.system_name = "desk", .subsystem = &run_bench_subsystem, .foreign = &run_bench_foreign,
                            .module = "work.run", .area = run_bench_area, .area_bytes = sizeof run_bench_area,
                            .system_number = RUN_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = run_bench_journal, .journal_bytes = sizeof run_bench_journal,
                               .step_bytes = RUN_BENCH_STEP_BYTES, .inputs = run_bench_inputs,
                               .input_count = sizeof run_bench_inputs / sizeof run_bench_inputs[0]};
    memset(&run_bench_storage, 0, sizeof run_bench_storage);
    run_bench_fill(run_bench_pb_hash, WORK_HASH_BYTES, 17);
    return evtest_kit_open(&run_bench_evkit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *run_bench_kit(void) {
    return &run_bench_evkit;
}

const run_state *run_bench_state(void) {
    return &run_bench_storage;
}

bool run_bench_preset(const run_state *state) {
    return evtest_kit_preset(&run_bench_evkit, "work.run", state, sizeof *state) == EVTEST_OK;
}

void run_bench_fill(uint8_t *dest, uint32_t count, uint8_t seed) {
    for (uint32_t index = 0; index < count; index++) {
        uint32_t value = ((uint32_t)seed + index) & 0xFFu;
        memcpy(&dest[index], &value, 1u);
    }
}

void run_bench_make_step(run_step *step, uint8_t kind, uint8_t flags, uint32_t cap_ticks) {
    memset(step, 0, sizeof *step);
    step->kind = kind;
    step->flags = flags;
    step->cap_ticks = cap_ticks;
    step->pos_x = 100;
    step->pos_y = 200;
}

void run_bench_set_hash(uint8_t seed) {
    run_bench_fill(run_bench_pb_hash, WORK_HASH_BYTES, seed);
}

evtest_rc run_bench_step_raw(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = run_bench_time_us, .stored = true};
    return evtest_kit_step(&run_bench_evkit, &event);
}

evtest_rc run_bench_load(const run_step *steps, uint16_t count, uint16_t gate_step, uint32_t budget) {
    work_playbook_loaded header = {0};
    uint32_t bytes;
    memcpy(header.playbook_hash, run_bench_pb_hash, WORK_HASH_BYTES);
    header.wait_budget_ticks = budget;
    header.step_count = count;
    header.gate_step = gate_step;
    bytes = run_pack_playbook(&header, steps, run_bench_pack_buf, sizeof run_bench_pack_buf);
    if (bytes == 0u) return EVTEST_INVALID;
    return run_bench_step_raw(WORK_PLAYBOOK_LOADED, run_bench_pack_buf, bytes);
}

evtest_rc run_bench_load_capped(const run_step *steps, uint16_t count, uint32_t step_cap) {
    work_playbook_loaded header = {0};
    uint32_t bytes;
    memcpy(header.playbook_hash, run_bench_pb_hash, WORK_HASH_BYTES);
    header.step_cap = step_cap;
    header.step_count = count;
    header.gate_step = count;
    header.gate_step -= 1u;
    bytes = run_pack_playbook(&header, steps, run_bench_pack_buf, sizeof run_bench_pack_buf);
    if (bytes == 0u) return EVTEST_INVALID;
    return run_bench_step_raw(WORK_PLAYBOOK_LOADED, run_bench_pack_buf, bytes);
}

evtest_rc run_bench_want(uint8_t flags, uint8_t hash_seed) {
    work_site_start_allowed event = {0};
    run_bench_fill(event.job_id, WORK_JOB_ID_BYTES, 1);
    run_bench_fill(event.pub_id, WORK_PUB_ID_BYTES, 2);
    run_bench_fill(event.playbook_hash, WORK_HASH_BYTES, hash_seed);
    run_bench_fill(event.content_hash, WORK_HASH_BYTES, 3);
    event.site_id = 7;
    event.flags = flags;
    return run_bench_step_raw(WORK_SITE_START_ALLOWED, &event, sizeof event);
}

evtest_rc run_bench_tick(uint32_t count) {
    work_tick event = {.count = count};
    return run_bench_step_raw(WORK_TICK, &event, sizeof event);
}

evtest_rc run_bench_clock_tick(uint32_t at_s, uint32_t missed) {
    clock_tick event = {.at_s = at_s, .missed = missed};
    return run_bench_step_raw(RUN_BENCH_FOREIGN_CLOCK_TICK, &event, sizeof event);
}

evtest_rc run_bench_input_done(uint64_t request_id) {
    work_guest_input_done event = {.request_id = request_id};
    return run_bench_step_raw(RUN_BENCH_FOREIGN_INPUT_DONE, &event, sizeof event);
}

evtest_rc run_bench_monitor_down(uint64_t session_num, uint8_t reason) {
    work_guest_monitor_down event = {.session_num = session_num, .reason = reason};
    return run_bench_step_raw(RUN_BENCH_FOREIGN_MONITOR_DOWN, &event, sizeof event);
}

evtest_rc run_bench_monitor_up(uint64_t session_num) {
    guest_monitor_up event = {.session_num = session_num};
    return run_bench_step_raw(RUN_BENCH_FOREIGN_MONITOR_UP, &event, sizeof event);
}

evtest_rc run_bench_vm_event(uint64_t session_num, uint8_t kind) {
    work_guest_vm_event event = {.session_num = session_num, .kind = kind};
    return run_bench_step_raw(RUN_BENCH_FOREIGN_VM_EVENT, &event, sizeof event);
}

evtest_rc run_bench_verify_timeout_set(uint32_t timeout_ticks) {
    work_verify_timeout_set event = {.timeout_ticks = timeout_ticks};
    return run_bench_step_raw(WORK_VERIFY_TIMEOUT_SET, &event, sizeof event);
}

evtest_rc run_bench_frame(uint8_t seed, uint32_t step_num) {
    guest_screen_frame event = {0};
    event.frame_seq = 1;
    event.step_num = step_num;
    event.byte_len = 1024;
    event.width = 1280;
    event.height = 800;
    run_bench_fill(event.hash, WORK_HASH_BYTES, seed);
    return run_bench_step_raw(RUN_BENCH_FOREIGN_SCREEN_FRAME, &event, sizeof event);
}

evtest_rc run_bench_answer(uint8_t answer_code, uint32_t run_id, uint16_t step_index) {
    work_verify_answered event = {0};
    run_bench_fill(event.frame_hash, WORK_HASH_BYTES, 9);
    event.run_id = run_id;
    event.step_index = step_index;
    event.answer_code = answer_code;
    return run_bench_step_raw(WORK_VERIFY_ANSWERED, &event, sizeof event);
}

evtest_rc run_bench_replied(uint8_t qkind, uint8_t answer_code, uint32_t run_id, uint16_t step_index) {
    work_verify_replied event = {0};
    run_bench_fill(event.frame_hash, WORK_HASH_BYTES, 9);
    event.run_id = run_id;
    event.step_index = step_index;
    event.answer_code = answer_code;
    event.question_kind = qkind;
    return run_bench_step_raw(WORK_VERIFY_REPLIED, &event, sizeof event);
}

evtest_rc run_bench_preview_ended(uint32_t run_id, uint16_t step_index, uint8_t passed, uint8_t fields_checked) {
    work_preview_ended event = {0};
    event.run_id = run_id;
    event.step_index = step_index;
    event.passed = passed;
    event.stop_reason = passed != 0u ? WORK_STOP_NONE : WORK_STOP_PREVIEW_DIFFERS;
    event.fields_checked = fields_checked;
    return run_bench_step_raw(WORK_PREVIEW_ENDED, &event, sizeof event);
}

evtest_rc run_bench_readback_ended(uint32_t run_id, uint8_t result, uint8_t stop_reason, uint8_t next_action) {
    work_readback_ended event = {0};
    event.run_id = run_id;
    event.result = result;
    event.stop_reason = stop_reason;
    event.next_action = next_action;
    return run_bench_step_raw(WORK_READBACK_ENDED, &event, sizeof event);
}

evtest_rc run_bench_gate_open(uint32_t run_id, uint16_t step_index) {
    work_gate_opened event = {0};
    run_bench_fill(event.job_id, WORK_JOB_ID_BYTES, 1);
    run_bench_fill(event.pub_id, WORK_PUB_ID_BYTES, 2);
    event.run_id = run_id;
    event.step_index = step_index;
    return run_bench_step_raw(WORK_GATE_OPENED, &event, sizeof event);
}

evtest_rc run_bench_gate_refuse(uint32_t run_id, uint16_t step_index, uint8_t reason) {
    work_gate_refused event = {0};
    run_bench_fill(event.job_id, WORK_JOB_ID_BYTES, 1);
    run_bench_fill(event.pub_id, WORK_PUB_ID_BYTES, 2);
    event.run_id = run_id;
    event.step_index = step_index;
    event.reason = reason;
    return run_bench_step_raw(WORK_GATE_REFUSED, &event, sizeof event);
}

evtest_rc run_bench_lock(void) {
    guest_console_locked event = {{0}};
    return run_bench_step_raw(RUN_BENCH_FOREIGN_CONSOLE_LOCKED, &event, sizeof event);
}

evtest_rc run_bench_unlock(void) {
    guest_console_unlocked event = {{0}};
    return run_bench_step_raw(RUN_BENCH_FOREIGN_CONSOLE_UNLOCKED, &event, sizeof event);
}

evtest_rc run_bench_input_refused(uint16_t reason) {
    guest_input_refused event = {.reason = reason};
    return run_bench_step_raw(RUN_BENCH_FOREIGN_INPUT_REFUSED, &event, sizeof event);
}

evtest_rc run_bench_driver_refused(uint16_t detail) {
    guest_input_refused event = {.reason = GUEST_REFUSE_DRIVER, .detail = detail};
    return run_bench_step_raw(RUN_BENCH_FOREIGN_INPUT_REFUSED, &event, sizeof event);
}

evtest_rc run_bench_screen_refused(uint16_t reason) {
    guest_screen_refused event = {.reason = reason};
    return run_bench_step_raw(RUN_BENCH_FOREIGN_SCREEN_REFUSED, &event, sizeof event);
}

evtest_rc run_bench_restart(void) {
    return evtest_kit_start(&run_bench_evkit, 2u, run_bench_time_us);
}

uint32_t run_bench_outputs(void) {
    return evtest_output_count(&run_bench_evkit.bench);
}

uint16_t run_bench_out_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&run_bench_evkit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

const unsigned char *run_bench_out_payload(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&run_bench_evkit.bench, index, &head, &payload)) return NULL;
    return payload;
}

uint32_t run_bench_out_len(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&run_bench_evkit.bench, index, &head, &payload)) return 0;
    return head.len;
}

bool run_bench_has_output_kind(uint16_t kind) {
    uint32_t count = run_bench_outputs();
    for (uint32_t index = 0; index < count; index++) {
        if (run_bench_out_kind(index) == kind) return true;
    }
    return false;
}

bool run_bench_out_rejected(uint16_t reason) {
    work_rejected event;
    uint32_t count = run_bench_outputs();
    for (uint32_t index = 0; index < count; index++) {
        if (run_bench_out_kind(index) == WORK_REJECTED) {
            memcpy(&event, run_bench_out_payload(index), sizeof event);
            return event.reason == reason;
        }
    }
    return false;
}

bool run_bench_out_ended(uint8_t result, uint8_t stop_reason, uint8_t next_action) {
    work_run_ended event;
    uint32_t count = run_bench_outputs();
    for (uint32_t index = 0; index < count; index++) {
        if (run_bench_out_kind(index) == WORK_RUN_ENDED) {
            memcpy(&event, run_bench_out_payload(index), sizeof event);
            return event.result == result && event.stop_reason == stop_reason && event.next_action == next_action;
        }
    }
    return false;
}

void run_bench_record_outputs(run_bench_trace *trace) {
    uint32_t count = run_bench_outputs();
    for (uint32_t index = 0; index < count && trace->count < RUN_BENCH_TRACE_MAX; index++) {
        uint32_t len = run_bench_out_len(index);
        run_bench_record *slot = &trace->items[trace->count];
        if (len > RUN_BENCH_REC_BYTES) len = RUN_BENCH_REC_BYTES;
        memset(slot, 0, sizeof *slot);
        slot->kind = run_bench_out_kind(index);
        slot->len = len;
        memcpy(slot->bytes, run_bench_out_payload(index), len);
        trace->count += 1u;
    }
}

void run_bench_clear_journal_restart(void) {
    testfit_sure(evtest_kit_refold(&run_bench_evkit) == EVTEST_OK);
}
