#include <string.h>

#include "systems/desk/work/verify/tests/verify_bench.h"

enum {
    VB_AREA_BYTES = 131072,
    VB_STEP_BYTES = 32768,
    VB_JOURNAL_BYTES = 524288,
    VB_SYSTEM = 1
};

static _Alignas(8) unsigned char vb_area[VB_AREA_BYTES];
static _Alignas(8) unsigned char vb_journal[VB_JOURNAL_BYTES];
static _Alignas(8) unsigned char vb_pack_buf[8192];
static work_field_ref vb_refs_buf[WORK_PREVIEW_FIELDS_MAX];
static verify_state vb_storage;
static evtest_kit vb_evkit;
static const int64_t vb_time_us = INT64_C(1700000000000000);

static const ev_entry *const vb_foreign_entries[] = {
    &guest_console_unlocked_entry,
    &clock_tick_entry,
    &clock_wake_entry,
};

static const ev_catalog vb_foreign = {
    .name = "desk.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = vb_foreign_entries,
    .entry_count = sizeof vb_foreign_entries / sizeof vb_foreign_entries[0],
};

static const ev_bind vb_binds[] = {
    {0, VB_FOREIGN_CLICK},
    {1, VB_FOREIGN_TYPE},
    {2, VB_FOREIGN_KEY},
    {3, VB_FOREIGN_SCREEN_WANTED},
    {4, VB_FOREIGN_SCREEN_FRAME},
    {5, VB_FOREIGN_CONSOLE_LOCKED},
    {6, VB_FOREIGN_CONSOLE_UNLOCKED},
    {7, VB_FOREIGN_MOVE},
    {8, VB_FOREIGN_CLOCK_TICK},
    {9, VB_FOREIGN_CLOCK_WAKE},
};

static const ev_instance vb_instances[] = {
    {.module = &verify_module, .state = &vb_storage, .state_bytes = sizeof vb_storage,
     .binds = vb_binds, .bind_count = sizeof vb_binds / sizeof vb_binds[0]},
};

static const ev_subsystem vb_subsystem = {
    .name = "work",
    .catalog = &work_catalog,
    .instances = vb_instances,
    .instance_count = 1,
};

static const ev_kind_ref vb_inputs[] = {
    {WORK_PLAYBOOK_LOADED, &work_playbook_loaded_entry},
    {WORK_READBACK_LOADED, &work_readback_loaded_entry},
    {WORK_RUN_STARTED, &work_run_started_entry},
    {WORK_TYPED_CONTENT, &work_typed_content_entry},
    {WORK_TYPED_FIELDS, &work_typed_fields_entry},
    {WORK_PREVIEW_FIELDS, &work_preview_fields_entry},
    {WORK_VERIFY_ANSWERED, &work_verify_answered_entry},
    {WORK_VERIFY_REPLIED, &work_verify_replied_entry},
    {WORK_STEP_STARTED, &work_step_started_entry},
    {WORK_STEP_ENDED, &work_step_ended_entry},
    {WORK_RUN_ENDED, &work_run_ended_entry},
    {WORK_TICK, &work_tick_entry},
    {WORK_VERIFY_TIMEOUT_SET, &work_verify_timeout_set_entry},
    {WORK_READBACK_WAIT_SET, &work_readback_wait_set_entry},
    {WORK_READBACK_ADDRESS, &work_readback_address_entry},
    {VB_FOREIGN_SCREEN_FRAME, &work_guest_screen_frame_entry},
    {VB_FOREIGN_CONSOLE_LOCKED, &work_guest_console_locked_entry},
    {VB_FOREIGN_CONSOLE_UNLOCKED, &guest_console_unlocked_entry},
    {VB_FOREIGN_CLOCK_TICK, &clock_tick_entry},
};

bool vb_open(void) {
    evtest_config config = {.system_name = "desk", .subsystem = &vb_subsystem, .foreign = &vb_foreign,
                            .module = "work.verify", .area = vb_area, .area_bytes = sizeof vb_area,
                            .system_number = VB_SYSTEM};
    evtest_kit_config extra = {.journal = vb_journal, .journal_bytes = sizeof vb_journal,
                               .step_bytes = VB_STEP_BYTES, .inputs = vb_inputs,
                               .input_count = sizeof vb_inputs / sizeof vb_inputs[0]};
    memset(&vb_storage, 0, sizeof vb_storage);
    return evtest_kit_open(&vb_evkit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *vb_kit(void) {
    return &vb_evkit;
}

const verify_state *vb_state(void) {
    return &vb_storage;
}

bool vb_preset(const verify_state *state) {
    return evtest_kit_preset(&vb_evkit, "work.verify", state, sizeof *state) == EVTEST_OK;
}

void vb_fill(uint8_t *dest, uint32_t count, uint8_t seed) {
    for (uint32_t index = 0; index < count; index++) {
        uint32_t value = ((uint32_t)seed + index) & 0xFFu;
        memcpy(&dest[index], &value, 1u);
    }
}

void vb_make_step(work_step *step, uint8_t kind, uint8_t flags) {
    memset(step, 0, sizeof *step);
    step->kind = kind;
    step->flags = flags;
    step->pos_x = 120;
    step->pos_y = 240;
}

evtest_rc vb_step_raw(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = vb_time_us, .stored = true};
    return evtest_kit_step(&vb_evkit, &event);
}

evtest_rc vb_load_playbook(const work_step *steps, uint16_t count, uint16_t gate_step) {
    work_playbook_loaded header = {0};
    uint32_t head_bytes = WORK_PLAYBOOK_LOADED_BYTES;
    uint32_t tail_bytes = (uint32_t)count * WORK_STEP_BYTES;
    if (head_bytes + tail_bytes > sizeof vb_pack_buf) return EVTEST_INVALID;
    vb_fill(header.playbook_hash, WORK_HASH_BYTES, 17);
    header.step_count = count;
    header.gate_step = gate_step;
    memcpy(vb_pack_buf, &header, head_bytes);
    memcpy(vb_pack_buf + head_bytes, steps, tail_bytes);
    return vb_step_raw(WORK_PLAYBOOK_LOADED, vb_pack_buf, head_bytes + tail_bytes);
}

evtest_rc vb_load_readback(const work_step *steps, uint16_t count, uint16_t max_tries, uint16_t spacing) {
    work_readback_loaded header = {0};
    uint32_t bytes;
    vb_fill(header.playbook_hash, WORK_HASH_BYTES, 17);
    header.max_tries = max_tries;
    header.spacing_ticks = spacing;
    header.step_count = count;
    header.address_step = 0u;
    bytes = verify_pack_readback(&header, steps, vb_pack_buf, sizeof vb_pack_buf);
    if (bytes == 0u) return EVTEST_INVALID;
    return vb_step_raw(WORK_READBACK_LOADED, vb_pack_buf, bytes);
}

evtest_rc vb_start_run(uint32_t run_id, uint8_t flags, uint8_t content_seed) {
    work_run_started event = {0};
    vb_fill(event.job_id, WORK_JOB_ID_BYTES, 1);
    vb_fill(event.pub_id, WORK_PUB_ID_BYTES, 2);
    vb_fill(event.playbook_hash, WORK_HASH_BYTES, 17);
    vb_fill(event.content_hash, WORK_HASH_BYTES, content_seed);
    event.run_id = run_id;
    event.step_count = 3;
    event.site_id = 5;
    event.flags = flags;
    return vb_step_raw(WORK_RUN_STARTED, &event, sizeof event);
}

evtest_rc vb_typed(uint32_t run_id, uint16_t step_index, uint8_t content_seed) {
    work_typed_content event = {0};
    vb_fill(event.content_hash, WORK_HASH_BYTES, content_seed);
    event.run_id = run_id;
    event.step_index = step_index;
    return vb_step_raw(WORK_TYPED_CONTENT, &event, sizeof event);
}

evtest_rc vb_preview(vb_ask ask, const uint8_t *fields, uint16_t count) {
    work_preview_fields header = {0};
    uint32_t bytes;
    if (count == 0u || count > WORK_PREVIEW_FIELDS_MAX) return EVTEST_INVALID;
    memset(vb_refs_buf, 0, sizeof vb_refs_buf);
    vb_fill(header.frame_hash, WORK_HASH_BYTES, ask.frame_seed);
    header.run_id = ask.run_id;
    header.step_index = ask.step_index;
    header.field_count = count;
    for (uint16_t index = 0; index < count; index++) {
        uint8_t field_seed = 40u;
        field_seed += fields[index];
        vb_refs_buf[index].field_code = fields[index];
        vb_fill(vb_refs_buf[index].field_hash, WORK_HASH_BYTES, field_seed);
    }
    bytes = verify_pack_preview(&header, vb_refs_buf, vb_pack_buf, sizeof vb_pack_buf);
    if (bytes == 0u) return EVTEST_INVALID;
    return vb_step_raw(WORK_PREVIEW_FIELDS, vb_pack_buf, bytes);
}

static work_typed_field vb_typed_recs[WORK_TYPED_FIELDS_MAX];

evtest_rc vb_typed_fields(uint32_t run_id, uint16_t step_index, const uint8_t *fields, uint16_t count) {
    work_typed_fields header = {0};
    uint32_t tail_bytes = (uint32_t)count * WORK_TYPED_FIELD_BYTES;
    if (count == 0u || count > WORK_TYPED_FIELDS_MAX) return EVTEST_INVALID;
    memset(vb_typed_recs, 0, sizeof vb_typed_recs);
    header.run_id = run_id;
    header.step_index = step_index;
    header.field_count = count;
    for (uint16_t index = 0; index < count; index++) {
        uint8_t field_seed = 40u;
        field_seed += fields[index];
        vb_typed_recs[index].field_code = fields[index];
        vb_typed_recs[index].field_len = 8u;
        vb_fill(vb_typed_recs[index].field_hash, WORK_HASH_BYTES, field_seed);
    }
    memcpy(vb_pack_buf, &header, WORK_TYPED_FIELDS_BYTES);
    memcpy(vb_pack_buf + WORK_TYPED_FIELDS_BYTES, vb_typed_recs, tail_bytes);
    return vb_step_raw(WORK_TYPED_FIELDS, vb_pack_buf, WORK_TYPED_FIELDS_BYTES + tail_bytes);
}

evtest_rc vb_replied(vb_ask ask, uint8_t qkind, uint8_t code) {
    work_verify_replied event = {0};
    vb_fill(event.frame_hash, WORK_HASH_BYTES, ask.frame_seed);
    event.run_id = ask.run_id;
    event.step_index = ask.step_index;
    event.question_code = ask.qid;
    event.answer_code = code;
    event.question_kind = qkind;
    return vb_step_raw(WORK_VERIFY_REPLIED, &event, sizeof event);
}

evtest_rc vb_answer(vb_ask ask, uint8_t code) {
    work_verify_answered event = {0};
    vb_fill(event.frame_hash, WORK_HASH_BYTES, ask.frame_seed);
    event.run_id = ask.run_id;
    event.step_index = ask.step_index;
    event.question_code = ask.qid;
    event.answer_code = code;
    return vb_step_raw(WORK_VERIFY_ANSWERED, &event, sizeof event);
}

evtest_rc vb_step_started(uint32_t run_id, uint16_t step_index, uint8_t phase) {
    work_step_started event = {0};
    event.run_id = run_id;
    event.step_index = step_index;
    event.step_kind = WORK_STEP_CLICK;
    event.phase = phase;
    event.attempt = 1;
    return vb_step_raw(WORK_STEP_STARTED, &event, sizeof event);
}

evtest_rc vb_step_ended(uint32_t run_id, uint16_t step_index, uint8_t result) {
    work_step_ended event = {0};
    event.run_id = run_id;
    event.step_index = step_index;
    event.result = result;
    return vb_step_raw(WORK_STEP_ENDED, &event, sizeof event);
}

evtest_rc vb_run_ended(uint32_t run_id, uint8_t result, uint8_t next_action) {
    work_run_ended event = {0};
    vb_fill(event.job_id, WORK_JOB_ID_BYTES, 1);
    vb_fill(event.pub_id, WORK_PUB_ID_BYTES, 2);
    event.run_id = run_id;
    event.last_step = 2;
    event.result = result;
    event.next_action = next_action;
    return vb_step_raw(WORK_RUN_ENDED, &event, sizeof event);
}

evtest_rc vb_tick(uint32_t count) {
    work_tick event = {.count = count};
    return vb_step_raw(WORK_TICK, &event, sizeof event);
}

evtest_rc vb_clock_tick(uint32_t at_s, uint32_t missed) {
    clock_tick event = {.at_s = at_s, .missed = missed};
    return vb_step_raw(VB_FOREIGN_CLOCK_TICK, &event, sizeof event);
}

evtest_rc vb_verify_timeout_set(uint32_t timeout_ticks) {
    work_verify_timeout_set event = {.timeout_ticks = timeout_ticks};
    return vb_step_raw(WORK_VERIFY_TIMEOUT_SET, &event, sizeof event);
}

evtest_rc vb_rb_wait_set(uint32_t wait_ticks) {
    work_readback_wait_set event = {.wait_ticks = wait_ticks};
    return vb_step_raw(WORK_READBACK_WAIT_SET, &event, sizeof event);
}

evtest_rc vb_frame(uint8_t seed, uint32_t step_num) {
    guest_screen_frame event = {0};
    event.frame_seq = 1;
    event.step_num = step_num;
    event.byte_len = 1024;
    event.width = 1280;
    event.height = 800;
    vb_fill(event.hash, WORK_HASH_BYTES, seed);
    return vb_step_raw(VB_FOREIGN_SCREEN_FRAME, &event, sizeof event);
}

evtest_rc vb_address(uint32_t run_id, uint16_t step_index, const char *url) {
    work_readback_address header = {0};
    uint32_t head_bytes = WORK_READBACK_ADDRESS_BYTES;
    uint16_t url_len = 0;
    while (url[url_len] != '\0' && url_len < WORK_READBACK_URL_MAX) {
        url_len += 1u;
    }
    header.run_id = run_id;
    header.step_index = step_index;
    header.url_bytes = url_len;
    memcpy(vb_pack_buf, &header, head_bytes);
    if (url_len > 0u) memcpy(vb_pack_buf + head_bytes, url, url_len);
    return vb_step_raw(WORK_READBACK_ADDRESS, vb_pack_buf, head_bytes + url_len);
}

evtest_rc vb_lock(void) {
    guest_console_locked event = {{0}};
    return vb_step_raw(VB_FOREIGN_CONSOLE_LOCKED, &event, sizeof event);
}

evtest_rc vb_unlock(void) {
    guest_console_unlocked event = {{0}};
    return vb_step_raw(VB_FOREIGN_CONSOLE_UNLOCKED, &event, sizeof event);
}

evtest_rc vb_restart(void) {
    return evtest_kit_start(&vb_evkit, 2u, vb_time_us);
}

uint32_t vb_outputs(void) {
    return evtest_output_count(&vb_evkit.bench);
}

uint16_t vb_out_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&vb_evkit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

const unsigned char *vb_out_payload(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&vb_evkit.bench, index, &head, &payload)) return NULL;
    return payload;
}

uint32_t vb_out_len(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&vb_evkit.bench, index, &head, &payload)) return 0;
    return head.len;
}

bool vb_has_kind(uint16_t kind) {
    uint32_t count = vb_outputs();
    for (uint32_t index = 0; index < count; index++) {
        if (vb_out_kind(index) == kind) return true;
    }
    return false;
}

bool vb_out_gate_refused(uint8_t reason) {
    work_gate_refused event;
    uint32_t count = vb_outputs();
    for (uint32_t index = 0; index < count; index++) {
        if (vb_out_kind(index) == WORK_GATE_REFUSED) {
            memcpy(&event, vb_out_payload(index), sizeof event);
            return event.reason == reason;
        }
    }
    return false;
}

bool vb_out_gate_result(uint8_t result, uint8_t sub_reason, uint8_t frame_seed) {
    work_gate_result event;
    uint8_t expected[WORK_HASH_BYTES];
    uint32_t count = vb_outputs();
    vb_fill(expected, WORK_HASH_BYTES, frame_seed);
    for (uint32_t index = 0; index < count; index++) {
        if (vb_out_kind(index) == WORK_GATE_RESULT) {
            memcpy(&event, vb_out_payload(index), sizeof event);
            return event.result == result && event.refuse_reason == sub_reason &&
                   memcmp(event.frame_hash, expected, WORK_HASH_BYTES) == 0;
        }
    }
    return false;
}

bool vb_out_preview_ended(uint8_t passed, uint8_t stop_reason, uint8_t field_code) {
    work_preview_ended event;
    uint32_t count = vb_outputs();
    for (uint32_t index = 0; index < count; index++) {
        if (vb_out_kind(index) == WORK_PREVIEW_ENDED) {
            memcpy(&event, vb_out_payload(index), sizeof event);
            return event.passed == passed && event.stop_reason == stop_reason && event.field_code == field_code;
        }
    }
    return false;
}

bool vb_out_rb_ended(uint8_t result, uint8_t next_action, uint8_t stop_reason, uint16_t tries) {
    work_readback_ended event;
    uint32_t count = vb_outputs();
    for (uint32_t index = 0; index < count; index++) {
        if (vb_out_kind(index) == WORK_READBACK_ENDED) {
            memcpy(&event, vb_out_payload(index), sizeof event);
            return event.result == result && event.next_action == next_action &&
                   event.stop_reason == stop_reason && event.tries_done == tries;
        }
    }
    return false;
}

void vb_record_outputs(vb_trace *trace) {
    uint32_t count = vb_outputs();
    for (uint32_t index = 0; index < count && trace->count < VB_TRACE_MAX; index++) {
        uint32_t len = vb_out_len(index);
        vb_record *slot = &trace->items[trace->count];
        if (len > VB_REC_BYTES) len = VB_REC_BYTES;
        memset(slot, 0, sizeof *slot);
        slot->kind = vb_out_kind(index);
        slot->len = len;
        memcpy(slot->bytes, vb_out_payload(index), len);
        trace->count += 1u;
    }
}

bool vb_any_submit_emitted(void) {
    uint32_t count = vb_outputs();
    for (uint32_t index = 0; index < count; index++) {
        uint16_t kind = vb_out_kind(index);
        if (kind == VB_FOREIGN_CLICK) {
            guest_input_click_wanted click;
            memcpy(&click, vb_out_payload(index), sizeof click);
            if ((click.flags & GUEST_INPUT_FLAG_SUBMIT) != 0u) return true;
        } else if (kind == VB_FOREIGN_KEY) {
            guest_input_key_wanted key;
            memcpy(&key, vb_out_payload(index), sizeof key);
            if ((key.flags & GUEST_INPUT_FLAG_SUBMIT) != 0u) return true;
        } else if (kind == WORK_GATE_OPENED) {
            return true;
        }
    }
    return false;
}
