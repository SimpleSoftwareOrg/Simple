#include <string.h>

#include "apps/desk/app/desk_app.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"
#include "systems/desk/guest/screen/screen.h"
#include "systems/desk/work/club_calls/club_calls.h"

const desk_app_bridge_row desk_app_bridge_table[DESK_APP_BRIDGE_COUNT] = {
    {WORK_GUEST_MOVE_WANTED, GUEST_INPUT_MOVE_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_GUEST_CLICK_WANTED, GUEST_INPUT_CLICK_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_GUEST_TYPE_WANTED, GUEST_INPUT_TYPE_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_GUEST_BLOB_TYPE_WANTED, GUEST_INPUT_BLOB_TYPE_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_GUEST_KEY_WANTED, GUEST_INPUT_KEY_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_GUEST_SCREEN_WANTED, GUEST_SCREEN_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_RUN_STARTED, GUEST_INPUT_RUN_STARTED, DESK_BRIDGE_RUN_STARTED, {0}},
    {GUEST_INPUT_REFUSED, WORK_GUEST_INPUT_REFUSED, DESK_BRIDGE_COPY, {0}},
    {GUEST_SCREEN_FRAME, WORK_GUEST_SCREEN_FRAME, DESK_BRIDGE_COPY, {0}},
    {GUEST_SCREEN_REFUSED, WORK_GUEST_SCREEN_REFUSED, DESK_BRIDGE_COPY, {0}},
    {GUEST_CONSOLE_LOCKED, WORK_GUEST_CONSOLE_LOCKED, DESK_BRIDGE_COPY, {0}},
    {GUEST_INPUT_DONE, WORK_GUEST_INPUT_DONE, DESK_BRIDGE_COPY, {0}},
    {GUEST_MONITOR_DOWN, WORK_GUEST_MONITOR_DOWN, DESK_BRIDGE_COPY, {0}},
    {GUEST_VM_EVENT, WORK_GUEST_VM_EVENT, DESK_BRIDGE_COPY, {0}},
    {GUEST_CONSOLE_LANDMARK_WANTED, WORK_GUEST_LANDMARK_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_GUEST_LANDMARK_CHECKED, GUEST_CONSOLE_LANDMARK_CHECKED, DESK_BRIDGE_COPY, {0}},
};

static const uint16_t desk_app_external_kinds[] = {
    GUEST_INPUT_CAPS_SET,
    GUEST_INPUT_SEED_SET,
    GUEST_INPUT_FRAME_SET,
    GUEST_SCREEN_SIZE_SET,
    GUEST_CONSOLE_SETTINGS_SET,
    GUEST_CONSOLE_LANDMARK_SET,
    GUEST_CONSOLE_LANDMARK_CHECKED,
    WORK_PLAYBOOK_LOADED,
    WORK_PLAYBOOK_MODS_SET,
    WORK_READBACK_LOADED,
    WORK_STEP_CLASSES_SET,
    WORK_RETENTION_SET,
    WORK_SITE_REST_SET,
    WORK_SITE_HOURS_SET,
    WORK_FRAMECHECK_WANTED,
    WORK_RUN_WANTED,
    WORK_TYPED_CONTENT,
    WORK_PREVIEW_FIELDS,
    WORK_VERIFY_ANSWERED,
    WORK_VERIFY_REPLIED,
    WORK_VERIFY_USAGE,
    WORK_READBACK_ADDRESS,
    WORK_SITE_CLEARED,
    WORK_SITE_ENABLED_SET,
    WORK_SITE_RESTED,
    WORK_CLUB_CONFIG_SET,
    WORK_READBACK_WAIT_SET,
    WORK_VERIFY_TIMEOUT_SET,
    WORK_MEDIA_DIR_SET,
    WORK_PAGE_PLAN_LOADED,
};

bool desk_app_is_external_input(uint16_t kind) {
    size_t count = sizeof desk_app_external_kinds / sizeof desk_app_external_kinds[0];
    if (kind == GUEST_INPUT_MOVE_WANTED || kind == GUEST_INPUT_CLICK_WANTED ||
        kind == GUEST_INPUT_TYPE_WANTED || kind == GUEST_INPUT_KEY_WANTED) {
        return false;
    }
    for (size_t idx = 0u; idx < count; idx++) {
        if (desk_app_external_kinds[idx] == kind) {
            return true;
        }
    }
    return false;
}

static const desk_app_bridge_row *desk_app_find_bridge(uint16_t outlet_kind) {
    for (size_t idx = 0u; idx < DESK_APP_BRIDGE_COUNT; idx++) {
        if (desk_app_bridge_table[idx].outlet_kind == outlet_kind) {
            return &desk_app_bridge_table[idx];
        }
    }
    return NULL;
}

static bool desk_app_build_run_started(const unsigned char *payload, uint32_t len, desk_app_queued *out_entry) {
    work_run_started started;
    guest_input_run_started guest_start;
    if (payload == NULL || len != sizeof started) {
        return false;
    }
    memcpy(&started, payload, sizeof started);
    memset(&guest_start, 0, sizeof guest_start);
    guest_start.run_id = started.run_id;
    guest_start.site_id = started.site_id;
    uint32_t out_len = sizeof guest_start;
    out_entry->kind = GUEST_INPUT_RUN_STARTED;
    out_entry->len = out_len;
    memcpy(out_entry->payload, &guest_start, sizeof guest_start);
    return true;
}

bool desk_app_translate_bridge(uint16_t outlet_kind, const unsigned char *payload, uint32_t len,
                               desk_app_queued *out_entry) {
    const desk_app_bridge_row *row = desk_app_find_bridge(outlet_kind);
    if (row == NULL || out_entry == NULL || len > DESK_APP_QUEUE_PAYLOAD_MAX) {
        return false;
    }
    if (payload == NULL && len > 0u) {
        return false;
    }
    memset(out_entry, 0, sizeof *out_entry);
    if (row->form == DESK_BRIDGE_RUN_STARTED) {
        return desk_app_build_run_started(payload, len, out_entry);
    }
    out_entry->kind = row->input_kind;
    out_entry->len = len;
    if (len > 0u) {
        memcpy(out_entry->payload, payload, len);
    }
    return true;
}

bool desk_app_enqueue_host(desk_app *app, uint16_t kind, const void *payload, uint32_t len) {
    desk_app_queued *slot;
    uint32_t index;
    if (len > DESK_APP_QUEUE_PAYLOAD_MAX || (payload == NULL && len > 0u)) {
        return false;
    }
    if (app->host_count >= DESK_APP_QUEUE_CAP) {
        if (app->counts.host_dropped < UINT64_MAX) app->counts.host_dropped++;
        return false;
    }
    index = (app->host_head + app->host_count) % DESK_APP_QUEUE_CAP;
    slot = &app->host_q[index];
    memset(slot, 0, sizeof *slot);
    slot->kind = kind;
    slot->len = len;
    if (len > 0u) memcpy(slot->payload, payload, len);
    app->host_count++;
    return true;
}

static void desk_app_bridge_from_outlet(desk_app *app, const evhost_delivery *delivery) {
    uint32_t index;
    desk_app_queued *slot;
    if (desk_app_find_bridge(delivery->head.kind) == NULL) return;
    if (app->bridge_count >= DESK_APP_QUEUE_CAP) {
        if (app->counts.bridge_dropped < UINT64_MAX) app->counts.bridge_dropped++;
        return;
    }
    index = (app->bridge_head + app->bridge_count) % DESK_APP_QUEUE_CAP;
    slot = &app->bridge_q[index];
    if (desk_app_translate_bridge(delivery->head.kind, delivery->payload, delivery->head.len, slot)) {
        app->bridge_count++;
        if (app->counts.bridge_pushed < UINT64_MAX) app->counts.bridge_pushed++;
    }
}

bool desk_app_enqueue_mon(desk_app *app, const desk_app_mon_req *req) {
    uint32_t slot;
    if (app->mon_count >= DESK_APP_QUEUE_CAP) {
        if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
        return false;
    }
    if (app->mon_count == 0u) app->mon_release_refused = 0u;
    slot = (app->mon_head + app->mon_count) % DESK_APP_QUEUE_CAP;
    app->mon_q[slot] = *req;
    app->mon_count++;
    return true;
}

static void desk_app_fail_request(desk_app *app, uint64_t request_id) {
    guest_input_failed fail = {.request_id = request_id, .error_code = DESK_APP_ERR_CANCELLED};
    (void)desk_app_enqueue_host(app, GUEST_INPUT_FAILED, &fail, sizeof fail);
}

static void desk_app_fail_dropped(desk_app *app) {
    bool told = false;
    uint64_t last = 0u;
    for (uint32_t index = 0u; index < app->mon_count; index++) {
        const desk_app_mon_req *req = &app->mon_q[(app->mon_head + index) % DESK_APP_QUEUE_CAP];
        if (req->kind == DESK_MON_SHOT || (told && req->request_id == last)) continue;
        desk_app_fail_request(app, req->request_id);
        told = true;
        last = req->request_id;
    }
}

static bool desk_app_refused_locked(desk_app *app, uint64_t request_id) {
    if (!desk_app_host_locked(app)) return false;
    if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
    desk_app_fail_request(app, request_id);
    return true;
}

void desk_app_queue_cancel_monitor(desk_app *app) {
    if (app->mon_count > 0u) {
        desk_app_fail_dropped(app);
        app->counts.monitor_cancelled += app->mon_count;
        app->mon_head = 0u;
        app->mon_count = 0u;
    }
    app->mon_number.stopped = 1u;
    app->mon_word.state = DESK_WORD_NONE;
    if (desk_app_keys_any(&app->mon_keys_down)) app->mon_release_pending = 1u;
}

bool desk_app_host_locked(const desk_app *app) {
    uint32_t bytes = 0u;
    const guest_gate_state *gate;
    if (consolelock_is_locked(&app->consolelock_drv)) {
        return true;
    }
    gate = desk_app_selector_state(app, app->sel_gate, &bytes);
    return gate == NULL || bytes != sizeof *gate || guest_gate_is_locked(gate);
}

static bool desk_app_flush_one(desk_app *app, desk_app_queued *queue, uint32_t *head, uint32_t *count) {
    desk_app_queued *entry = &queue[*head];
    evhost_input input = {
        .system = DESK_APP_SYSTEM,
        .kind = entry->kind,
        .len = entry->len,
        .payload = entry->payload,
    };
    evhost_rc pushed = evhost_push(&app->host, &input);
    if (pushed == EVHOST_FULL) {
        return false;
    }
    *head = (*head + 1u) % DESK_APP_QUEUE_CAP;
    (*count)--;
    if (pushed != EVHOST_OK && app->counts.host_dropped < UINT64_MAX) {
        app->counts.host_dropped++;
    }
    return true;
}

void desk_app_flush_host_queue(desk_app *app) {
    while (app->host_count > 0u) {
        if (!desk_app_flush_one(app, app->host_q, &app->host_head, &app->host_count)) {
            return;
        }
    }
}

void desk_app_flush_queues(desk_app *app) {
    desk_app_flush_host_queue(app);
    while (app->bridge_count > 0u) {
        if (!desk_app_flush_one(app, app->bridge_q, &app->bridge_head, &app->bridge_count)) {
            return;
        }
    }
}

static void desk_app_capture_mon_move(desk_app *app, const unsigned char *payload, uint32_t len) {
    guest_input_pointer_move move;
    desk_app_mon_req req;
    if (len != sizeof move) {
        if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
        return;
    }
    memcpy(&move, payload, sizeof move);
    if (desk_app_refused_locked(app, move.request_id)) return;
    memset(&req, 0, sizeof req);
    req.kind = DESK_MON_MOVE;
    req.pos_x = move.pos_x;
    req.pos_y = move.pos_y;
    req.request_id = move.request_id;
    (void)desk_app_enqueue_mon(app, &req);
}

static void desk_app_capture_mon_button(desk_app *app, const unsigned char *payload, uint32_t len) {
    guest_input_button button;
    desk_app_mon_req req;
    if (len != sizeof button) {
        if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
        return;
    }
    memcpy(&button, payload, sizeof button);
    if (desk_app_refused_locked(app, button.request_id)) return;
    memset(&req, 0, sizeof req);
    req.kind = DESK_MON_BUTTON;
    req.button_or_pressed = button.button;
    req.key_or_pad = button.pressed;
    req.request_id = button.request_id;
    (void)desk_app_enqueue_mon(app, &req);
}

static void desk_app_capture_mon_key(desk_app *app, const unsigned char *payload, uint32_t len) {
    guest_input_key key_ev;
    desk_app_mon_req req;
    if (len != sizeof key_ev) {
        if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
        return;
    }
    memcpy(&key_ev, payload, sizeof key_ev);
    if (desk_app_refused_locked(app, key_ev.request_id)) return;
    memset(&req, 0, sizeof req);
    req.kind = DESK_MON_KEY;
    req.button_or_pressed = key_ev.pressed;
    req.key_or_pad = key_ev.key_code;
    req.request_id = key_ev.request_id;
    (void)desk_app_enqueue_mon(app, &req);
}

static bool desk_app_landmark_shot(const desk_app *app, const guest_screen_wanted *wanted) {
    if ((uint32_t)wanted->step_num != (uint32_t)GUEST_SCREEN_LANDMARK_STEP) return false;
    return !consolelock_is_locked(&app->consolelock_drv);
}

static void desk_app_capture_mon_shot(desk_app *app, const unsigned char *payload, uint32_t len) {
    guest_screen_wanted wanted;
    desk_app_mon_req req;
    if (len != sizeof wanted) {
        if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
        return;
    }
    memcpy(&wanted, payload, sizeof wanted);
    if (desk_app_host_locked(app) && !desk_app_landmark_shot(app, &wanted)) {
        if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
        return;
    }
    memset(&req, 0, sizeof req);
    req.kind = DESK_MON_SHOT;
    req.pos_x = wanted.step_num;
    (void)desk_app_enqueue_mon(app, &req);
}

static void desk_app_capture_mon_blob_key(desk_app *app, const unsigned char *payload, uint32_t len) {
    guest_input_blob_key bkey;
    desk_app_mon_req req;
    if (len != sizeof bkey) {
        if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
        return;
    }
    memcpy(&bkey, payload, sizeof bkey);
    if (desk_app_refused_locked(app, bkey.request_id)) return;
    memset(&req, 0, sizeof req);
    req.kind = DESK_MON_BLOB_KEY;
    req.pos_x = bkey.offset;
    req.pos_y = bkey.length;
    req.key_index = bkey.key_index;
    req.request_id = bkey.request_id;
    memcpy(req.blob_hash, bkey.blob_hash, EV_BLOB_HASH_BYTES);
    (void)desk_app_enqueue_mon(app, &req);
}

static bool desk_app_observe_mon(desk_app *app, uint16_t kind, const unsigned char *payload, uint32_t len) {
    if (kind == GUEST_DRIVER_POINTER_MOVE) desk_app_capture_mon_move(app, payload, len);
    else if (kind == GUEST_DRIVER_BUTTON) desk_app_capture_mon_button(app, payload, len);
    else if (kind == GUEST_DRIVER_KEY) desk_app_capture_mon_key(app, payload, len);
    else if (kind == GUEST_DRIVER_BLOB_KEY) desk_app_capture_mon_blob_key(app, payload, len);
    else if (kind == GUEST_DRIVER_SCREEN_WANTED) desk_app_capture_mon_shot(app, payload, len);
    else return false;
    return true;
}

static bool desk_app_is_media_clear_kind(uint16_t kind) {
    return kind == WORK_RUN_ENDED || kind == WORK_SITE_START_REFUSED ||
           kind == WORK_REJECTED || kind == WORK_CLUB_REPORT_QUEUED;
}

static bool desk_app_is_verifier_note(uint16_t kind) {
    return kind == WORK_VERIFY_ASKED || kind == WORK_PREVIEW_ASKED || kind == GUEST_CONSOLE_LANDMARK_WANTED;
}

static bool desk_app_is_verifier_clear(uint16_t kind) {
    return kind == WORK_RUN_ENDED || kind == WORK_PREVIEW_ENDED || kind == WORK_READBACK_ENDED;
}

static void desk_app_observe_outlet(desk_app *app, uint16_t kind, const unsigned char *payload, uint32_t len) {
    if (desk_app_observe_mon(app, kind, payload, len)) return;
    if (kind == WORK_MEDIA_STAGE_WANTED) {
        desk_media_note_stage_wanted(app, payload, len);
        return;
    }
    if (desk_app_is_media_clear_kind(kind)) (void)desk_media_clear(app);
    if (desk_app_is_verifier_note(kind)) desk_app_note_verifier(app, kind, payload, len);
    else if (desk_app_is_verifier_clear(kind)) desk_app_clear_verifier(app, kind, payload, len);
}

static void desk_app_clear_before_claim(desk_app *app) {
    uint32_t club_bytes = 0u;
    uint32_t cbind_bytes = 0u;
    const club_calls_state *club = desk_app_selector_state(app, app->sel_club_calls, &club_bytes);
    const content_bind_state *cbind = desk_app_selector_state(app, app->sel_content_bind, &cbind_bytes);
    bool idle_bind = cbind == NULL || cbind_bytes != sizeof *cbind || cbind->phase == CBIND_PHASE_IDLE;
    if (club != NULL && club_bytes == sizeof *club && club->active_op == CLUB_OP_CLAIM && idle_bind) {
        (void)desk_media_clear(app);
    }
}

static void desk_app_after_deliver(desk_app *app, const evhost_delivery *delivery) {
    if (delivery->head.kind == WORK_RUN_STARTED && !guest_gate_closing_escape_allowed(&app->mon_number)) {
        app->mon_number = (guest_gate_number){0};
    }
    if (delivery->head.kind == GUEST_CONSOLE_LOCKED) {
        desk_app_queue_cancel_monitor(app);
        app->mon_number.person = 1u;
        app->landmark_wait.active = 0u;
    } else if (delivery->head.kind == WORK_RUN_ENDED) {
        desk_app_queue_cancel_monitor(app);
    }
    if (app->observer != NULL) app->observer(app->observer_context, delivery);
    desk_app_bridge_from_outlet(app, delivery);
    desk_app_observe_outlet(app, delivery->head.kind, delivery->payload, delivery->head.len);
}

static bool desk_app_is_claim_request(uint16_t kind) {
    return kind == WORK_OUTCALL_REQUEST || kind == WORK_OUTCALL_REQUEST_HEADERS;
}

bool desk_app_deliver(void *context, const evhost_delivery *delivery) {
    desk_app *app = context;
    if (app == NULL || delivery == NULL) return false;
    if (!delivery->again && delivery->system == DESK_APP_SYSTEM && desk_app_is_claim_request(delivery->head.kind)) {
        desk_app_clear_before_claim(app);
    }
    if (!drvloop_deliver(&app->loop, delivery)) return false;
    if (delivery->again || delivery->system != DESK_APP_SYSTEM) return true;
    if (desk_app_handle_driver(app, delivery)) {
        desk_app_flush_host_queue(app);
        return true;
    }
    desk_app_after_deliver(app, delivery);
    return true;
}
