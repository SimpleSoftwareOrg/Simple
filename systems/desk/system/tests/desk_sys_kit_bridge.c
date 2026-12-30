#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

static bool desk_kit_is_locked(const desk_sys_kit *kit) {
    return guest_gate_is_locked(desk_sys_kit_gate(kit)) || screen_is_console_locked(desk_sys_kit_screen(kit));
}

static void desk_kit_record_submit(desk_sys_kit *kit, uint8_t flags) {
    if ((flags & GUEST_INPUT_FLAG_SUBMIT) == 0u) return;
    kit->counts.submit_intents += 1u;
    kit->counts.submit_in_run += 1u;
    if (kit->counts.submit_in_run > kit->counts.submit_max_per_run) {
        kit->counts.submit_max_per_run = kit->counts.submit_in_run;
    }
    if (desk_kit_is_locked(kit) || run_console_is_locked(desk_sys_kit_run(kit))) {
        kit->counts.submit_while_locked += 1u;
    }
    if (kit->gate_open_track == 0u) kit->counts.submit_while_gate_closed += 1u;
}

static void desk_kit_push_driver_row(desk_sys_kit *kit, const desk_kit_driver_ev *row) {
    if (kit->drv_trace_count < DESK_KIT_DRV_TRACE_MAX) {
        kit->drv_trace[kit->drv_trace_count] = *row;
        kit->drv_trace_count += 1u;
    } else {
        kit->drv_trace_overflow = 1u;
    }
}

static uint64_t desk_kit_move_row(desk_sys_kit *kit, const unsigned char *payload, desk_kit_driver_ev *row) {
    guest_input_pointer_move move;
    memcpy(&move, payload, sizeof move);
    kit->counts.driver_moves += 1u;
    row->pos_x = move.pos_x;
    row->pos_y = move.pos_y;
    row->delay_us = move.delay_us;
    return move.request_id;
}

static uint64_t desk_kit_button_row(desk_sys_kit *kit, const unsigned char *payload, desk_kit_driver_ev *row) {
    guest_input_button button;
    memcpy(&button, payload, sizeof button);
    kit->counts.driver_buttons += 1u;
    row->button = button.button;
    row->pressed = button.pressed;
    row->delay_us = button.delay_us;
    return button.request_id;
}

static uint64_t desk_kit_key_row(desk_sys_kit *kit, const unsigned char *payload, desk_kit_driver_ev *row) {
    guest_input_key key_ev;
    memcpy(&key_ev, payload, sizeof key_ev);
    kit->counts.driver_keys += 1u;
    row->key_code = key_ev.key_code;
    row->pressed = key_ev.pressed;
    row->delay_us = key_ev.delay_us;
    return key_ev.request_id;
}

static uint64_t desk_kit_blob_key_row(desk_sys_kit *kit, const unsigned char *payload, desk_kit_driver_ev *row) {
    guest_input_blob_key bkey;
    static unsigned char scratch[CBIND_JPULL_SCRATCH];
    uint16_t key_code = 0u;
    uint8_t pressed = 0u;
    memcpy(&bkey, payload, sizeof bkey);
    kit->counts.driver_keys += 1u;
    row->delay_us = bkey.delay_us;
    for (uint32_t idx = 0u; idx < DESK_KIT_BLOB_SLOTS; idx++) {
        const desk_kit_blob *slot = &kit->extra_blobs[idx];
        if (slot->present != 0u && memcmp(slot->hash, bkey.blob_hash, 32u) == 0 &&
            bkey.offset <= slot->bytes && bkey.length <= slot->bytes - bkey.offset) {
            cbind_key_query query = {slot->data + bkey.offset, bkey.length, bkey.key_index, scratch, sizeof scratch};
            if (cbind_blob_key_at(&query, &key_code, &pressed)) { row->key_code = key_code; row->pressed = pressed; }
            break;
        }
    }
    return bkey.request_id;
}

static uint64_t desk_kit_driver_req_id(desk_sys_kit *kit, uint16_t kind, const unsigned char *payload) {
    desk_kit_driver_ev row = {.kind = kind};
    uint64_t req_id;
    if (kind == GUEST_DRIVER_POINTER_MOVE) req_id = desk_kit_move_row(kit, payload, &row);
    else if (kind == GUEST_DRIVER_BUTTON) req_id = desk_kit_button_row(kit, payload, &row);
    else if (kind == GUEST_DRIVER_BLOB_KEY) req_id = desk_kit_blob_key_row(kit, payload, &row);
    else req_id = desk_kit_key_row(kit, payload, &row);
    desk_kit_push_driver_row(kit, &row);
    return req_id;
}

static void desk_kit_observe_driver(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    kit->has_pending_input = 1u;
    kit->pending_input_id = desk_kit_driver_req_id(kit, head->kind, payload);
    if (desk_kit_is_locked(kit)) kit->counts.driver_while_locked += 1u;
    if (kit->lock_seen != 0u) kit->counts.driver_after_lock += 1u;
    if (kit->landmark_passed_since_lock == 0u) kit->counts.driver_without_landmark += 1u;
}

static void desk_kit_observe_lock(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    if (head->kind == GUEST_CONSOLE_LOCKED) {
        kit->lock_seen = 1u;
        kit->landmark_passed_since_lock = 0u;
        kit->seen_passed_landmark = 0u;
        kit->gate_open_track = 0u;
        testfit_sure(desk_sys_kit_enqueue(kit, WORK_GUEST_CONSOLE_LOCKED, payload, head->len));
    } else if (head->kind == GUEST_CONSOLE_UNLOCKED) {
        kit->lock_seen = 0u;
        if (kit->seen_passed_landmark != 0u) kit->landmark_passed_since_lock = 1u;
        kit->seen_passed_landmark = 0u;
    } else if (head->kind == GUEST_CONSOLE_STOP_REQUESTED) {
        kit->counts.stop_req_count += 1u;
    }
}

static void desk_kit_observe_screen_wanted(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    guest_screen_wanted wanted;
    if (head->len != sizeof wanted) return;
    memcpy(&wanted, payload, sizeof wanted);
    kit->has_pending_screen = 1u;
    kit->pending_screen_step = wanted.step_num;
    kit->counts.captures_wanted += 1u;
    if (screen_is_console_locked(desk_sys_kit_screen(kit))) kit->counts.captures_while_locked += 1u;
    if (kit->lock_seen != 0u) kit->counts.captures_after_lock += 1u;
    if (kit->landmark_passed_since_lock == 0u) kit->counts.captures_without_landmark += 1u;
}

static void desk_kit_observe_guest(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    if (head->kind == GUEST_DRIVER_POINTER_MOVE || head->kind == GUEST_DRIVER_BUTTON ||
        head->kind == GUEST_DRIVER_KEY || head->kind == GUEST_DRIVER_BLOB_KEY) {
        desk_kit_observe_driver(kit, head, payload);
    } else if (head->kind == GUEST_CONSOLE_LANDMARK_WANTED) {
        memcpy(&kit->pending_landmark, payload, sizeof kit->pending_landmark);
        kit->has_pending_landmark = 1u;
        testfit_sure(desk_sys_kit_enqueue(kit, WORK_GUEST_LANDMARK_WANTED, payload, head->len));
    } else if (head->kind == GUEST_DRIVER_SCREEN_WANTED) {
        desk_kit_observe_screen_wanted(kit, head, payload);
    } else if (head->kind == GUEST_CLOCK_WAKE) {
        kit->counts.guest_clock_wakes += 1u;
    } else {
        desk_kit_observe_lock(kit, head, payload);
    }
}

static void desk_kit_bridge_guest_reply(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    if (head->kind == GUEST_INPUT_REFUSED) {
        testfit_sure(desk_sys_kit_enqueue(kit, WORK_GUEST_INPUT_REFUSED, payload, head->len));
    } else if (head->kind == GUEST_SCREEN_FRAME) {
        testfit_sure(desk_sys_kit_enqueue(kit, WORK_GUEST_SCREEN_FRAME, payload, head->len));
    } else if (head->kind == GUEST_SCREEN_REFUSED) {
        testfit_sure(desk_sys_kit_enqueue(kit, WORK_GUEST_SCREEN_REFUSED, payload, head->len));
    } else if (head->kind == GUEST_INPUT_DONE) {
        testfit_sure(desk_sys_kit_enqueue(kit, WORK_GUEST_INPUT_DONE, payload, head->len));
    } else if (head->kind == GUEST_MONITOR_DOWN) {
        testfit_sure(desk_sys_kit_enqueue(kit, WORK_GUEST_MONITOR_DOWN, payload, head->len));
    } else if (head->kind == GUEST_VM_EVENT) {
        testfit_sure(desk_sys_kit_enqueue(kit, WORK_GUEST_VM_EVENT, payload, head->len));
    }
}

static void desk_kit_bridge_run_started(desk_sys_kit *kit, const unsigned char *payload) {
    work_run_started started;
    guest_input_run_started guest_start = {0};
    memcpy(&started, payload, sizeof started);
    guest_start.run_id = started.run_id;
    guest_start.site_id = started.site_id;
    kit->counts.submit_in_run = 0u;
    kit->gate_open_track = 0u;
    testfit_sure(desk_sys_kit_enqueue(kit, GUEST_INPUT_RUN_STARTED, &guest_start, sizeof guest_start));
}

static void desk_kit_observe_work_input(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    if (head->kind == WORK_GUEST_MOVE_WANTED) {
        testfit_sure(desk_sys_kit_enqueue(kit, GUEST_INPUT_MOVE_WANTED, payload, head->len));
    } else if (head->kind == WORK_GUEST_CLICK_WANTED) {
        guest_input_click_wanted click;
        memcpy(&click, payload, sizeof click);
        desk_kit_record_submit(kit, click.flags);
        testfit_sure(desk_sys_kit_enqueue(kit, GUEST_INPUT_CLICK_WANTED, payload, head->len));
    } else {
        guest_input_key_wanted key_ev;
        memcpy(&key_ev, payload, sizeof key_ev);
        desk_kit_record_submit(kit, key_ev.flags);
        testfit_sure(desk_sys_kit_enqueue(kit, GUEST_INPUT_KEY_WANTED, payload, head->len));
    }
}

static void desk_kit_observe_work_req(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    if (head->kind == WORK_GUEST_MOVE_WANTED || head->kind == WORK_GUEST_CLICK_WANTED ||
        head->kind == WORK_GUEST_KEY_WANTED) {
        desk_kit_observe_work_input(kit, head, payload);
    } else if (head->kind == WORK_GUEST_TYPE_WANTED) {
        testfit_sure(desk_sys_kit_enqueue(kit, GUEST_INPUT_TYPE_WANTED, payload, head->len));
    } else if (head->kind == WORK_GUEST_BLOB_TYPE_WANTED) {
        testfit_sure(desk_sys_kit_enqueue(kit, GUEST_INPUT_BLOB_TYPE_WANTED, payload, head->len));
    } else if (head->kind == WORK_GUEST_SCREEN_WANTED) {
        testfit_sure(desk_sys_kit_enqueue(kit, GUEST_SCREEN_WANTED, payload, head->len));
    } else if (head->kind == WORK_RUN_STARTED) {
        desk_kit_bridge_run_started(kit, payload);
    } else if (head->kind == WORK_RUN_ENDED || head->kind == WORK_PAGE_RELEASE_WANTED) {
        guest_input_end_wanted end = {{0}};
        testfit_sure(desk_sys_kit_enqueue(kit, GUEST_INPUT_END_WANTED, &end, sizeof end));
    }
}

static void desk_kit_observe_rb_end(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    work_readback_ended ended;
    memcpy(&ended, payload, sizeof ended);
    if (kit->counts.rb_ended_count < DESK_KIT_RB_ENDS_MAX) {
        kit->rb_ends[kit->counts.rb_ended_count] = ended;
    }
    kit->counts.rb_ended_count += 1u;
    kit->last_rb_url_len = 0u;
    if (ended.url_bytes <= WORK_READBACK_URL_MAX && head->len == sizeof ended + ended.url_bytes) {
        if (ended.url_bytes > 0u) memcpy(kit->last_rb_url, payload + sizeof ended, ended.url_bytes);
        kit->last_rb_url_len = ended.url_bytes;
    }
}

static void desk_kit_observe_gate(desk_sys_kit *kit, uint16_t kind, const unsigned char *payload) {
    if (kind == WORK_GATE_OPENED) {
        kit->counts.gate_opened_count += 1u;
        kit->gate_open_track = 1u;
    } else if (kind == WORK_GATE_REFUSED) {
        kit->counts.gate_refused_count += 1u;
        kit->gate_open_track = 0u;
    } else if (kind == WORK_GATE_RESULT) {
        memcpy(&kit->last_gate_result, payload, sizeof kit->last_gate_result);
    }
}

static void desk_kit_observe_verify_asked(desk_sys_kit *kit, const unsigned char *payload) {
    work_verify_asked asked;
    memcpy(&asked, payload, sizeof asked);
    if (asked.question_code == WORK_QID_READBACK_OUTCOME) {
        kit->pending_readback = asked;
        kit->has_pending_readback = 1u;
        return;
    }
    kit->pending_verify = asked;
    kit->has_pending_verify = 1u;
}

static void desk_kit_observe_work_status(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    if (head->kind == WORK_VERIFY_ASKED) {
        desk_kit_observe_verify_asked(kit, payload);
    } else if (head->kind == WORK_PREVIEW_ASKED) {
        memcpy(&kit->pending_preview, payload, sizeof kit->pending_preview);
        kit->has_pending_preview = 1u;
    } else if (head->kind == WORK_PREVIEW_ENDED) {
        memcpy(&kit->last_preview_ended, payload, sizeof kit->last_preview_ended);
        kit->counts.preview_ended_count += 1u;
    } else if (head->kind == WORK_RUN_STOP_DETAIL) {
        memcpy(&kit->last_stop_detail, payload, sizeof kit->last_stop_detail);
        kit->has_last_stop_detail = 1u;
    } else if (head->kind == WORK_STEP_STARTED) {
        kit->counts.steps_started += 1u;
    } else if (head->kind == WORK_GUEST_LANDMARK_CHECKED) {
        testfit_sure(desk_sys_kit_enqueue(kit, GUEST_CONSOLE_LANDMARK_CHECKED, payload, head->len));
    } else {
        desk_kit_observe_gate(kit, head->kind, payload);
    }
}

static void desk_kit_observe_run_end(desk_sys_kit *kit, const unsigned char *payload) {
    work_run_ended ended;
    memcpy(&ended, payload, sizeof ended);
    if (kit->counts.run_ended_count < DESK_KIT_RUN_ENDS_MAX) {
        kit->run_ends[kit->counts.run_ended_count] = ended;
    }
    kit->counts.run_ended_count += 1u;
    kit->gate_open_track = 0u;
}

static void desk_kit_observe_work_end(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    if (head->kind == WORK_RUN_ENDED) {
        desk_kit_observe_run_end(kit, payload);
    } else if (head->kind == WORK_READBACK_STARTED) {
        kit->counts.rb_started_count += 1u;
    } else if (head->kind == WORK_READBACK_ENDED) {
        desk_kit_observe_rb_end(kit, head, payload);
    } else if (head->kind == WORK_PERSON_NEEDED) {
        memcpy(&kit->last_person_needed, payload, sizeof kit->last_person_needed);
        kit->counts.person_needed_count += 1u;
    } else if (head->kind == WORK_SITE_START_REFUSED) {
        memcpy(&kit->last_site_refused, payload, sizeof kit->last_site_refused);
        kit->has_last_site_refused = 1u;
        kit->counts.site_refused_count += 1u;
    } else if (head->kind == WORK_REJECTED) {
        kit->counts.rejected_count += 1u;
    }
}

typedef struct desk_kit_req_tail {
    const unsigned char *payload;
    uint32_t len;
    uint32_t offset;
} desk_kit_req_tail;

typedef struct desk_kit_req_lens {
    uint8_t names[4];
    uint16_t values[4];
} desk_kit_req_lens;

static bool desk_kit_copy_req_names(desk_sys_kit *kit, const desk_kit_req_tail *tail,
                                    const desk_kit_req_lens *lens, uint32_t *offset) {
    for (size_t index = 0u; index < 4u; index++) {
        uint32_t count = lens->names[index];
        if (*offset > tail->len || count > tail->len - *offset || count >= 41u) return false;
        if (count > 0u) memcpy(kit->pending_req_header_names[index], tail->payload + *offset, count);
        kit->pending_req_header_names[index][count] = '\0';
        *offset += count;
    }
    return true;
}

static bool desk_kit_copy_req_values(desk_sys_kit *kit, const desk_kit_req_tail *tail,
                                     const desk_kit_req_lens *lens, uint32_t *offset) {
    for (size_t index = 0u; index < 4u; index++) {
        uint32_t count = lens->values[index];
        if (*offset > tail->len || count > tail->len - *offset || count >= 257u) return false;
        if (count > 0u) memcpy(kit->pending_req_header_values[index], tail->payload + *offset, count);
        kit->pending_req_header_values[index][count] = '\0';
        *offset += count;
    }
    return true;
}

static void desk_kit_req_lens_of(const outcall_request_headers *req, desk_kit_req_lens *lens) {
    lens->names[0] = req->header_name_bytes_1;
    lens->names[1] = req->header_name_bytes_2;
    lens->names[2] = req->header_name_bytes_3;
    lens->names[3] = req->header_name_bytes_4;
    lens->values[0] = req->header_value_bytes_1;
    lens->values[1] = req->header_value_bytes_2;
    lens->values[2] = req->header_value_bytes_3;
    lens->values[3] = req->header_value_bytes_4;
}

static bool desk_kit_parse_req_headers(desk_sys_kit *kit, const outcall_request_headers *req,
                                       const desk_kit_req_tail *tail) {
    desk_kit_req_lens lens;
    uint32_t offset = tail->offset;
    kit->pending_req_header_count = req->header_count <= 4u ? req->header_count : 4u;
    desk_kit_req_lens_of(req, &lens);
    if (!desk_kit_copy_req_names(kit, tail, &lens, &offset)) return false;
    if (!desk_kit_copy_req_values(kit, tail, &lens, &offset)) return false;
    return offset == tail->len;
}

static void desk_kit_observe_club_req(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    outcall_request_headers req;
    uint32_t body_off;
    if (head->len < sizeof req) return;
    memcpy(&req, payload, sizeof req);
    kit->pending_req = req;
    kit->has_pending_req = 1u;
    kit->counts.club_req_count += 1u;
    kit->pending_req_body_len = 0u;
    kit->pending_req_header_count = 0u;
    body_off = OUTCALL_REQUEST_HEADERS_BYTES + req.method_bytes + req.host_bytes + req.path_bytes +
               req.type_bytes + req.auth_bytes + req.capture_bytes;
    if (body_off <= head->len && head->len - body_off >= req.body_bytes && req.body_bytes <= DESK_KIT_REQ_BODY_MAX) {
        if (req.body_bytes > 0u) memcpy(kit->pending_req_body, payload + body_off, req.body_bytes);
        kit->pending_req_body_len = req.body_bytes;
        desk_kit_req_tail tail = {.payload = payload, .len = head->len, .offset = body_off + req.body_bytes};
        if (!desk_kit_parse_req_headers(kit, &req, &tail)) kit->pending_req_header_count = 0u;
    }
}

bool desk_sys_kit_req_header_is(const desk_sys_kit *kit, uint8_t index, const char *name, const char *value) {
    if (kit == NULL || name == NULL || value == NULL || index >= kit->pending_req_header_count) return false;
    return strcmp(kit->pending_req_header_names[index], name) == 0 &&
           strcmp(kit->pending_req_header_values[index], value) == 0;
}

static void desk_kit_observe_content(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    if (head->kind == WORK_MEDIA_STAGE_WANTED && head->len >= sizeof kit->pending_stage) {
        memcpy(&kit->pending_stage, payload, sizeof kit->pending_stage);
        kit->has_pending_stage = 1u;
    } else if (head->kind == WORK_CLUB_FAIL_DETAIL && head->len >= sizeof kit->last_fail_detail) {
        memcpy(&kit->last_fail_detail, payload, sizeof kit->last_fail_detail);
        kit->has_fail_detail = 1u;
    } else if (head->kind == WORK_CLOCK_WAKE) {
        kit->counts.work_clock_wakes += 1u;
    }
}

static void desk_kit_observe_club_report(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    if (head->kind == WORK_CLUB_REPORT_QUEUED) {
        if (kit->counts.club_report_queued_count < DESK_KIT_REPORTS_MAX && head->len >= sizeof(work_club_report_queued))
            memcpy(&kit->reports[kit->counts.club_report_queued_count], payload, sizeof(work_club_report_queued));
        kit->counts.club_report_queued_count += 1u;
    } else if (head->kind == WORK_CLUB_REPORT_DONE) {
        memcpy(&kit->last_report_done, payload, sizeof kit->last_report_done);
        kit->counts.club_report_done_count += 1u;
    }
}

static void desk_kit_observe_club(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    if (head->kind == WORK_OUTCALL_REQUEST_HEADERS) desk_kit_observe_club_req(kit, head, payload);
    else if (head->kind == WORK_CLUB_REPORT_QUEUED || head->kind == WORK_CLUB_REPORT_DONE) {
        desk_kit_observe_club_report(kit, head, payload);
    } else if (head->kind == WORK_CLUB_CLAIM_DONE) {
        memcpy(&kit->last_claim_done, payload, sizeof kit->last_claim_done);
        kit->counts.club_claim_done_count += 1u;
    } else if (head->kind == WORK_RUN_STOP_WANTED) {
        memcpy(&kit->last_stop_wanted, payload, sizeof kit->last_stop_wanted);
        kit->counts.club_stop_wanted_count += 1u;
    } else {
        desk_kit_observe_content(kit, head, payload);
    }
}

void desk_sys_kit_observe_and_bridge(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload) {
    desk_kit_observe_guest(kit, head, payload);
    desk_kit_bridge_guest_reply(kit, head, payload);
    desk_kit_observe_work_req(kit, head, payload);
    desk_kit_observe_work_status(kit, head, payload);
    desk_kit_observe_work_end(kit, head, payload);
    desk_kit_observe_club(kit, head, payload);
}
