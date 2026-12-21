#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

static const unsigned char *desk_kit_get_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    desk_sys_kit *kit = context;
    if (kit == NULL || hash == NULL || bytes == NULL) return NULL;
    if (kit->blob.present != 0u && memcmp(kit->blob.hash, hash, 32u) == 0) {
        *bytes = kit->blob.bytes;
        return kit->blob.data;
    }
    for (uint32_t idx = 0u; idx < DESK_KIT_BLOB_SLOTS; idx++) {
        if (kit->extra_blobs[idx].present != 0u && memcmp(kit->extra_blobs[idx].hash, hash, 32u) == 0) {
            *bytes = kit->extra_blobs[idx].bytes;
            return kit->extra_blobs[idx].data;
        }
    }
    return NULL;
}

static uint8_t desk_kit_consume_area(desk_sys_kit *kit, uint32_t start, uint32_t used, uint64_t input_seq) {
    uint32_t offset = start;
    uint8_t status = 1u;
    while (offset < used) {
        rawfile_record record;
        if (!rawfile_parse(kit->area + offset, used - offset, 0u, &record)) return 0u;
        if (record.size == 0u || record.size > used - offset) return 0u;
        if (!desk_sys_kit_journal_append(kit, &record.head, record.payload)) return 0u;
        if (record.head.kind == GUEST_SCREEN_REFUSED) status = 2u;
        if (record.head.seq != input_seq || record.head.kind == GUEST_MONITOR_DOWN ||
            record.head.kind == GUEST_VM_EVENT) {
            desk_sys_kit_observe_and_bridge(kit, &record.head, record.payload);
        }
        offset += record.size;
    }
    return status;
}

static evstep_input desk_kit_make_input(const desk_sys_kit *kit, uint16_t kind, const void *payload, uint32_t len) {
    evstep_input input = {0};
    input.head.len = len;
    input.head.kind = kind;
    input.head.seq = kit->next_seq;
    input.head.time_us = kit->time_us;
    input.payload = payload;
    return input;
}

static void desk_kit_track_landmark_input(desk_sys_kit *kit, const console_lock_state *before,
                                          const void *payload, uint32_t len) {
    guest_console_landmark_checked checked;
    if (before == NULL || len != sizeof checked) return;
    memcpy(&checked, payload, sizeof checked);
    if (before->awaiting_check == 0u) return;
    if (checked.check_id != before->active_check_id || checked.site_id != before->active_site_id) return;
    kit->seen_passed_landmark = checked.passed == GUEST_LANDMARK_PASSED ? 1u : 0u;
}

static uint8_t desk_kit_snapshot_lock(const desk_sys_kit *kit, uint16_t kind, console_lock_state *out) {
    const console_lock_state *lock_ptr = desk_sys_kit_console(kit);
    if (kind != GUEST_CONSOLE_LANDMARK_CHECKED || lock_ptr == NULL) return 0u;
    *out = *lock_ptr;
    return 1u;
}

static void desk_kit_finish_run_one(desk_sys_kit *kit, const evstep_input *input, uint8_t status) {
    (void)kit;
    (void)input;
    (void)status;
}

static evstep_engine desk_kit_make_engine(desk_sys_kit *kit) {
    return (evstep_engine){
        .plan = &kit->plan, .scratch = kit->scratch, .scratch_bytes = sizeof kit->scratch,
        .check_states = true, .blobs = desk_kit_get_blob, .blob_context = kit,
        .pages = kit->pages, .page_count = EVSTEP_BLOB_WINDOWS,
    };
}

static bool desk_kit_run_one(desk_sys_kit *kit, uint16_t kind, const void *payload, uint32_t len) {
    evstep_engine engine = desk_kit_make_engine(kit);
    evstep_input input = desk_kit_make_input(kit, kind, payload, len);
    evstep_area area = {.bytes = kit->area, .used = 0u, .cap = sizeof kit->area};
    evstep_result result = {0};
    console_lock_state before_lock = {0};
    uint8_t tracked = desk_kit_snapshot_lock(kit, kind, &before_lock);
    uint8_t status;
    memset(kit->area, 0, sizeof kit->area);
    kit->last_step_rc = evstep_run(&engine, &input, &area, &result);
    if (kit->last_step_rc != EVSTEP_DONE) return false;
    kit->next_seq = result.next_seq;
    kit->last_step_records = result.records;
    if (tracked != 0u) desk_kit_track_landmark_input(kit, &before_lock, payload, len);
    status = desk_kit_consume_area(kit, result.start, area.used, input.head.seq);
    if (status == 0u) return false;
    desk_kit_finish_run_one(kit, &input, status);
    return true;
}

static bool desk_kit_drain_queue(desk_sys_kit *kit) {
    uint32_t safety = 0u;
    while (kit->queue_count > 0u) {
        kit->active_item = kit->queue[kit->queue_head];
        kit->queue_head = (kit->queue_head + 1u) % DESK_KIT_QUEUE_CAP;
        kit->queue_count -= 1u;
        safety += 1u;
        if (safety > 128u) return false;
        if (!desk_kit_run_one(kit, kit->active_item.kind, kit->active_item.payload, kit->active_item.len)) {
            return false;
        }
    }
    return true;
}

bool desk_sys_kit_step(desk_sys_kit *kit, uint16_t kind, const void *payload, uint32_t len) {
    if (!desk_kit_run_one(kit, kind, payload, len)) return false;
    return desk_kit_drain_queue(kit);
}

static uint32_t desk_kit_refold_one(const desk_sys_kit *kit, uint32_t offset) {
    desk_kit_journal_head entry;
    ev_head head = {0};
    uint32_t total;
    if (kit->journal_used - offset < DESK_KIT_JHEAD_BYTES) return 0u;
    memcpy(&entry, kit->journal + offset, sizeof entry);
    total = DESK_KIT_JHEAD_BYTES + ((entry.len + 7u) & ~7u);
    if (total > kit->journal_used - offset) return 0u;
    head.len = entry.len;
    head.kind = entry.kind;
    head.seq = entry.seq;
    head.cause = entry.cause;
    head.time_us = entry.time_us;
    evstep_fold(&kit->plan, 0u, &head, kit->journal + offset + DESK_KIT_JHEAD_BYTES);
    return total;
}

static bool desk_kit_refold_journal(desk_sys_kit *kit) {
    uint32_t offset = 0u;
    evplan_clear_states(&kit->plan, 0u);
    kit->queue_head = 0u;
    kit->queue_count = 0u;
    while (offset < kit->journal_used) {
        uint32_t step = desk_kit_refold_one(kit, offset);
        if (step == 0u) return false;
        offset += step;
    }
    return true;
}

bool desk_sys_kit_restart(desk_sys_kit *kit, uint64_t starts) {
    ev_started started = {.starts = starts};
    if (!desk_kit_refold_journal(kit)) return false;
    kit->has_pending_input = 0u;
    kit->has_pending_screen = 0u;
    kit->has_pending_verify = 0u;
    kit->has_pending_preview = 0u;
    kit->has_pending_readback = 0u;
    kit->has_pending_req = 0u;
    return desk_sys_kit_step(kit, EV_KIND_STARTED, &started, sizeof started);
}

bool desk_sys_kit_drain_input(desk_sys_kit *kit) {
    uint32_t limit = 0u;
    while (kit->has_pending_input != 0u) {
        guest_input_sent sent = {.request_id = kit->pending_input_id};
        kit->has_pending_input = 0u;
        limit += 1u;
        if (limit > 512u) return false;
        if (!desk_sys_kit_step(kit, GUEST_INPUT_SENT, &sent, sizeof sent)) return false;
    }
    return true;
}

bool desk_sys_kit_answer_screen(desk_sys_kit *kit, uint8_t hash_seed) {
    guest_screen_captured cap = {0};
    if (kit->has_pending_screen == 0u) return false;
    kit->has_pending_screen = 0u;
    desk_sys_kit_fill(cap.hash, EV_BLOB_HASH_BYTES, hash_seed);
    cap.byte_len = 4096u;
    cap.width = 1280u;
    cap.height = 800u;
    return desk_sys_kit_step(kit, GUEST_SCREEN_CAPTURED, &cap, sizeof cap);
}

bool desk_sys_kit_answer_landmark(desk_sys_kit *kit, uint8_t passed) {
    guest_console_landmark_checked checked = {0};
    if (kit->has_pending_landmark == 0u) return false;
    kit->has_pending_landmark = 0u;
    checked.check_id = kit->pending_landmark.check_id;
    checked.site_id = kit->pending_landmark.site_id;
    checked.passed = passed;
    return desk_sys_kit_step(kit, GUEST_CONSOLE_LANDMARK_CHECKED, &checked, sizeof checked);
}

bool desk_sys_kit_answer_landmark_verify(desk_sys_kit *kit, uint8_t answer_code) {
    work_verify_replied ans = {0};
    if (kit->has_pending_verify == 0u) return false;
    kit->has_pending_verify = 0u;
    memcpy(ans.frame_hash, kit->pending_verify.frame_hash, sizeof ans.frame_hash);
    ans.run_id = kit->pending_verify.run_id;
    ans.step_index = kit->pending_verify.step_index;
    ans.question_code = kit->pending_verify.question_code;
    ans.answer_code = answer_code;
    ans.question_kind = WORK_QKIND_LANDMARK;
    return desk_sys_kit_step(kit, WORK_VERIFY_REPLIED, &ans, sizeof ans);
}

bool desk_sys_kit_answer_verify(desk_sys_kit *kit, uint8_t answer_code) {
    work_verify_replied ans = {0};
    if (kit->has_pending_verify == 0u) return false;
    kit->has_pending_verify = 0u;
    memcpy(ans.frame_hash, kit->pending_verify.frame_hash, sizeof ans.frame_hash);
    ans.run_id = kit->pending_verify.run_id;
    ans.step_index = kit->pending_verify.step_index;
    ans.question_code = kit->pending_verify.question_code;
    ans.answer_code = answer_code;
    ans.question_kind = WORK_QKIND_STEP;
    return desk_sys_kit_step(kit, WORK_VERIFY_REPLIED, &ans, sizeof ans);
}

bool desk_sys_kit_answer_readback(desk_sys_kit *kit, uint8_t answer_code) {
    work_verify_replied ans = {0};
    if (kit->has_pending_readback == 0u) return false;
    kit->has_pending_readback = 0u;
    memcpy(ans.frame_hash, kit->pending_readback.frame_hash, sizeof ans.frame_hash);
    ans.run_id = kit->pending_readback.run_id;
    ans.step_index = kit->pending_readback.step_index;
    ans.question_code = kit->pending_readback.question_code;
    ans.answer_code = answer_code;
    ans.question_kind = WORK_QKIND_READBACK;
    return desk_sys_kit_step(kit, WORK_VERIFY_REPLIED, &ans, sizeof ans);
}

bool desk_sys_kit_answer_preview(desk_sys_kit *kit, uint8_t answer_code) {
    work_verify_replied ans = {0};
    if (kit->has_pending_preview == 0u) return false;
    kit->has_pending_preview = 0u;
    memcpy(ans.frame_hash, kit->pending_preview.frame_hash, sizeof ans.frame_hash);
    ans.run_id = kit->pending_preview.run_id;
    ans.step_index = kit->pending_preview.step_index;
    ans.question_code = kit->pending_preview.question_code;
    ans.answer_code = answer_code;
    ans.question_kind = WORK_QKIND_PREVIEW;
    return desk_sys_kit_step(kit, WORK_VERIFY_REPLIED, &ans, sizeof ans);
}

bool desk_sys_kit_unlock_site(desk_sys_kit *kit, uint16_t site_id, uint8_t hash_seed) {
    guest_console_settings_set settings = {.probe_limit_ticks = 10u, .rest_ticks = 0u};
    guest_console_landmark_set site = {0};
    guest_console_probed probe = {.probe_time_us = kit->time_us, .status = GUEST_CONSOLE_PROBE_FREE};
    desk_sys_kit_fill(site.playbook_hash, EV_BLOB_HASH_BYTES, hash_seed);
    site.landmark_code = 1u;
    site.site_id = site_id;
    if (!desk_sys_kit_step(kit, GUEST_CONSOLE_SETTINGS_SET, &settings, sizeof settings)) return false;
    if (!desk_sys_kit_step(kit, GUEST_CONSOLE_LANDMARK_SET, &site, sizeof site)) return false;
    if (!desk_sys_kit_step(kit, GUEST_CONSOLE_PROBED, &probe, sizeof probe)) return false;
    return desk_sys_kit_answer_landmark(kit, GUEST_LANDMARK_PASSED);
}

bool desk_sys_kit_configure_guest(desk_sys_kit *kit, uint32_t action_cap, uint32_t run_cap, uint32_t submit_cap) {
    guest_input_frame_set frame = {.width = 1280u, .height = 800u};
    guest_screen_size_set screen_sz = {.width = 1280u, .height = 800u};
    guest_input_seed_set seed = {.seed = 42u};
    guest_input_caps_set caps = {
        .actions_per_run = action_cap,
        .runs_per_day = run_cap,
        .submits_per_site_per_day = submit_cap,
    };
    if (!desk_sys_kit_step(kit, GUEST_INPUT_FRAME_SET, &frame, sizeof frame)) return false;
    if (!desk_sys_kit_step(kit, GUEST_SCREEN_SIZE_SET, &screen_sz, sizeof screen_sz)) return false;
    if (!desk_sys_kit_step(kit, GUEST_INPUT_SEED_SET, &seed, sizeof seed)) return false;
    return desk_sys_kit_step(kit, GUEST_INPUT_CAPS_SET, &caps, sizeof caps);
}

bool desk_sys_kit_config_club(desk_sys_kit *kit, uint32_t renew_s, uint32_t base_s, uint32_t max_s) {
    club_calls_config_text parts = {
        .host = core_str_from_cstr("club.test.example"),
        .path = core_str_from_cstr("/mcp"),
        .secret_name = core_str_from_cstr("DESK_CLUB_TOKEN"),
    };
    work_club_config_set header = {
        .lease_renew_s = renew_s, .report_backoff_base_s = base_s, .report_backoff_max_s = max_s,
        .host_bytes = 17u, .path_bytes = 4u, .secret_name_bytes = 15u, .budget_ms = 5000u,
    };
    uint32_t len = club_calls_pack_config(&header, &parts, kit->work_buf, 512u);
    return len > 0u && desk_sys_kit_step(kit, WORK_CLUB_CONFIG_SET, kit->work_buf, len);
}

bool desk_sys_kit_monitor_up(desk_sys_kit *kit, uint64_t session_num) {
    guest_monitor_up event = {.session_num = session_num};
    return desk_sys_kit_step(kit, GUEST_MONITOR_UP, &event, sizeof event);
}

bool desk_sys_kit_monitor_down(desk_sys_kit *kit, uint64_t session_num, uint8_t reason) {
    guest_monitor_down event = {.session_num = session_num, .reason = reason};
    return desk_sys_kit_step(kit, GUEST_MONITOR_DOWN, &event, sizeof event);
}

bool desk_sys_kit_vm_event(desk_sys_kit *kit, uint64_t session_num, uint8_t kind) {
    guest_vm_event event = {.session_num = session_num, .kind = kind};
    return desk_sys_kit_step(kit, GUEST_VM_EVENT, &event, sizeof event);
}

bool desk_sys_kit_clock_tick(desk_sys_kit *kit, uint32_t missed) {
    clock_tick event = {.missed = missed};
    kit->time_us += (int64_t)(1u + missed) * INT64_C(1000000);
    return desk_sys_kit_step(kit, WORK_CLOCK_TICK, &event, sizeof event);
}

bool desk_sys_kit_guest_clock_tick(desk_sys_kit *kit, uint32_t missed) {
    clock_tick event = {.missed = missed};
    kit->time_us += (int64_t)(1u + missed) * INT64_C(1000000);
    return desk_sys_kit_step(kit, GUEST_CLOCK_TICK, &event, sizeof event);
}

static bool desk_kit_answer_blob(desk_sys_kit *kit, outcall_answered_headers *event, const void *body, uint32_t body_len) {
    uint32_t slot = kit->blob_slot_cursor % DESK_KIT_BLOB_SLOTS;
    if (!sha256_of(body, body_len, event->blob_hash)) return false;
    memcpy(kit->blob.hash, event->blob_hash, 32u);
    memcpy(kit->blob.data, body, body_len);
    kit->blob.bytes = body_len;
    kit->blob.present = 1u;
    memcpy(kit->extra_blobs[slot].hash, event->blob_hash, 32u);
    memcpy(kit->extra_blobs[slot].data, body, body_len);
    kit->extra_blobs[slot].bytes = body_len;
    kit->extra_blobs[slot].present = 1u;
    kit->blob_slot_cursor = slot + 1u;
    event->in_blob = 1u;
    return desk_sys_kit_step(kit, WORK_OUTCALL_ANSWERED_HEADERS, event, sizeof *event);
}

bool desk_sys_kit_answer_blob_bytes(desk_sys_kit *kit, uint16_t status, const void *body, uint32_t body_len) {
    outcall_answered_headers event = {0};
    if (kit->has_pending_req == 0u || body_len > DESK_KIT_BLOB_MAX) return false;
    kit->has_pending_req = 0u;
    event.go_seq = kit->pending_req.go_seq;
    event.status = status;
    event.outcome = OUTCALL_OUTCOME_OK;
    event.exchanged = 1u;
    if (status != 200u) return desk_sys_kit_step(kit, WORK_OUTCALL_ANSWERED_HEADERS, &event, sizeof event);
    return desk_kit_answer_blob(kit, &event, body, body_len);
}

bool desk_sys_kit_answer_stage(desk_sys_kit *kit, uint8_t succeeded, uint8_t image_count, uint8_t reason) {
    work_media_staged staged = {.lease_seq = kit->pending_stage.lease_seq, .succeeded = succeeded,
                                .image_count = image_count, .reason = reason};
    if (kit->has_pending_stage == 0u) return false;
    kit->has_pending_stage = 0u;
    memcpy(staged.job_id, kit->pending_stage.job_id, WORK_CONTENT_ID_BYTES);
    memcpy(staged.pub_id, kit->pending_stage.pub_id, WORK_CONTENT_ID_BYTES);
    return desk_sys_kit_step(kit, WORK_MEDIA_STAGED, &staged, sizeof staged);
}

bool desk_sys_kit_answer_club(desk_sys_kit *kit, uint16_t status, const char *body, bool as_blob) {
    size_t raw_len = strlen(body);
    uint32_t body_len = 0u;
    outcall_answered_headers event = {0};
    if (kit->has_pending_req == 0u || raw_len > DESK_KIT_BLOB_MAX) return false;
    memcpy(&body_len, &raw_len, sizeof body_len);
    kit->has_pending_req = 0u;
    event.go_seq = kit->pending_req.go_seq;
    event.body_bytes = as_blob ? 0u : body_len;
    event.status = status;
    event.outcome = OUTCALL_OUTCOME_OK;
    event.exchanged = 1u;
    if (as_blob) return desk_kit_answer_blob(kit, &event, body, body_len);
    memcpy(kit->work_buf, &event, sizeof event);
    if (body_len > 0u) memcpy(kit->work_buf + sizeof event, body, body_len);
    return desk_sys_kit_step(kit, WORK_OUTCALL_ANSWERED_HEADERS, kit->work_buf, OUTCALL_ANSWERED_HEADERS_BYTES + body_len);
}

bool desk_sys_kit_answer_club_outcome(desk_sys_kit *kit, uint8_t outcome, uint16_t status) {
    outcall_answered_headers event = {0};
    if (kit->has_pending_req == 0u) return false;
    kit->has_pending_req = 0u;
    event.go_seq = kit->pending_req.go_seq;
    event.status = status;
    event.outcome = outcome;
    event.exchanged = 0u;
    return desk_sys_kit_step(kit, WORK_OUTCALL_ANSWERED_HEADERS, &event, sizeof event);
}
