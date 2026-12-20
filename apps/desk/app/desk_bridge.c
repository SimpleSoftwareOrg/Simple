#include <string.h>

#include "apps/desk/app/desk_app.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"
#include "systems/desk/guest/screen/screen.h"

const desk_app_bridge_row desk_app_bridge_table[DESK_APP_BRIDGE_COUNT] = {
    {WORK_GUEST_MOVE_WANTED, GUEST_INPUT_MOVE_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_GUEST_CLICK_WANTED, GUEST_INPUT_CLICK_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_GUEST_TYPE_WANTED, GUEST_INPUT_TYPE_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_GUEST_KEY_WANTED, GUEST_INPUT_KEY_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_GUEST_SCREEN_WANTED, GUEST_SCREEN_WANTED, DESK_BRIDGE_COPY, {0}},
    {WORK_RUN_STARTED, GUEST_INPUT_RUN_STARTED, DESK_BRIDGE_RUN_STARTED, {0}},
    {GUEST_INPUT_REFUSED, WORK_GUEST_INPUT_REFUSED, DESK_BRIDGE_COPY, {0}},
    {GUEST_SCREEN_FRAME, WORK_GUEST_SCREEN_FRAME, DESK_BRIDGE_COPY, {0}},
    {GUEST_SCREEN_REFUSED, WORK_GUEST_SCREEN_REFUSED, DESK_BRIDGE_COPY, {0}},
    {GUEST_CONSOLE_LOCKED, WORK_GUEST_CONSOLE_LOCKED, DESK_BRIDGE_COPY, {0}},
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
    WORK_READBACK_LOADED,
    WORK_STEP_CLASSES_SET,
    WORK_RETENTION_SET,
    WORK_SITE_REST_SET,
    WORK_SITE_HOURS_SET,
    WORK_RUN_WANTED,
    WORK_TYPED_CONTENT,
    WORK_PREVIEW_FIELDS,
    WORK_VERIFY_ANSWERED,
    WORK_VERIFY_REPLIED,
    WORK_VERIFY_USAGE,
    WORK_READBACK_ADDRESS,
    WORK_SITE_CLEARED,
    WORK_CLUB_CONFIG_SET,
    WORK_READBACK_WAIT_SET,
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
    slot = (app->mon_head + app->mon_count) % DESK_APP_QUEUE_CAP;
    app->mon_q[slot] = *req;
    app->mon_count++;
    return true;
}

void desk_app_queue_cancel_monitor(desk_app *app) {
    if (app->mon_count > 0u) {
        app->counts.monitor_cancelled += app->mon_count;
        app->mon_head = 0u;
        app->mon_count = 0u;
    }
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

bool desk_app_screen_capturing(const desk_app *app) {
    uint32_t bytes = 0u;
    const screen_state *screen = desk_app_selector_state(app, app->sel_screen, &bytes);
    if (screen == NULL || bytes != sizeof *screen) {
        return false;
    }
    return !screen_is_console_locked(screen) && screen_is_capturing(screen);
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

void desk_app_flush_queues(desk_app *app) {
    while (app->host_count > 0u) {
        if (!desk_app_flush_one(app, app->host_q, &app->host_head, &app->host_count)) {
            return;
        }
    }
    while (app->bridge_count > 0u) {
        if (!desk_app_flush_one(app, app->bridge_q, &app->bridge_head, &app->bridge_count)) {
            return;
        }
    }
}

static void desk_app_capture_mon_move(desk_app *app, const unsigned char *payload, uint32_t len) {
    guest_input_pointer_move move;
    desk_app_mon_req req;
    if (len != sizeof move || desk_app_host_locked(app)) {
        if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
        return;
    }
    memcpy(&move, payload, sizeof move);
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
    if (len != sizeof button || desk_app_host_locked(app)) {
        if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
        return;
    }
    memcpy(&button, payload, sizeof button);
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
    if (len != sizeof key_ev || desk_app_host_locked(app)) {
        if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
        return;
    }
    memcpy(&key_ev, payload, sizeof key_ev);
    memset(&req, 0, sizeof req);
    req.kind = DESK_MON_KEY;
    req.button_or_pressed = key_ev.pressed;
    req.key_or_pad = key_ev.key_code;
    req.request_id = key_ev.request_id;
    (void)desk_app_enqueue_mon(app, &req);
}

static void desk_app_capture_mon_shot(desk_app *app, const unsigned char *payload, uint32_t len) {
    guest_screen_wanted wanted;
    desk_app_mon_req req;
    if (len != sizeof wanted || desk_app_host_locked(app) || !desk_app_screen_capturing(app)) {
        if (app->counts.monitor_cancelled < UINT64_MAX) app->counts.monitor_cancelled++;
        return;
    }
    memcpy(&wanted, payload, sizeof wanted);
    memset(&req, 0, sizeof req);
    req.kind = DESK_MON_SHOT;
    req.pos_x = wanted.step_num;
    (void)desk_app_enqueue_mon(app, &req);
}

static bool desk_app_observe_mon(desk_app *app, uint16_t kind, const unsigned char *payload, uint32_t len) {
    if (kind == GUEST_DRIVER_POINTER_MOVE) desk_app_capture_mon_move(app, payload, len);
    else if (kind == GUEST_DRIVER_BUTTON) desk_app_capture_mon_button(app, payload, len);
    else if (kind == GUEST_DRIVER_KEY) desk_app_capture_mon_key(app, payload, len);
    else if (kind == GUEST_SCREEN_WANTED) desk_app_capture_mon_shot(app, payload, len);
    else return false;
    return true;
}

static void desk_app_observe_outlet(desk_app *app, uint16_t kind, const unsigned char *payload, uint32_t len) {
    if (desk_app_observe_mon(app, kind, payload, len)) return;
    if (kind == WORK_VERIFY_ASKED || kind == WORK_PREVIEW_ASKED || kind == GUEST_CONSOLE_LANDMARK_WANTED) {
        desk_app_note_verifier(app, kind, payload, len);
    } else if (kind == WORK_RUN_ENDED || kind == WORK_PREVIEW_ENDED || kind == WORK_READBACK_ENDED) {
        desk_app_clear_verifier(app, kind, payload, len);
    } else if (kind == GUEST_CONSOLE_UNLOCKED) {
        app->club_wake_needed = 1u;
    }
}

bool desk_app_deliver(void *context, const evhost_delivery *delivery) {
    desk_app *app = context;
    if (app == NULL || delivery == NULL) {
        return false;
    }
    if (!drvloop_deliver(&app->loop, delivery)) {
        return false;
    }
    if (delivery->again || delivery->system != DESK_APP_SYSTEM) {
        return true;
    }
    if (delivery->head.kind == GUEST_CONSOLE_LOCKED) {
        desk_app_queue_cancel_monitor(app);
        app->landmark_wait.active = 0u;
    }
    desk_app_bridge_from_outlet(app, delivery);
    desk_app_observe_outlet(app, delivery->head.kind, delivery->payload, delivery->head.len);
    return true;
}
