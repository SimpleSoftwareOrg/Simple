#include <string.h>

#include "apps/desk/app/desk_app.h"
#include "lib/base/core/units.h"

static const int64_t desk_app_wall_most_s = INT64_MAX / CORE_MICROS_PER_SECOND - 1;

int64_t desk_app_wall_us(const desk_app *app) {
    ports_wall_time_t now = {0};
    if (app->config.wall.ops == NULL || app->config.wall.ops->now_utc == NULL) {
        return INT64_MIN;
    }
    if (app->config.wall.ops->now_utc(app->config.wall.ctx, &now) != PORTS_WALL_OK) {
        return INT64_MIN;
    }
    if (now.sec < -desk_app_wall_most_s || now.sec > desk_app_wall_most_s || now.ms >= CORE_MILLIS_PER_SECOND) {
        return INT64_MIN;
    }
    return now.sec * CORE_MICROS_PER_SECOND + (int64_t)now.ms * CORE_MICROS_PER_MILLI;
}

static bool desk_app_probe_says_more(const desk_app *app) {
    uint32_t waiting = 0u;
    uint8_t newest = 0u;
    for (uint32_t index = 0u; index < app->host_count; index++) {
        const desk_app_queued *entry = &app->host_q[(app->host_head + index) % DESK_APP_QUEUE_CAP];
        guest_console_probed probed;
        if (entry->kind != GUEST_CONSOLE_PROBED) continue;
        memcpy(&probed, entry->payload, sizeof probed);
        newest = probed.status;
        waiting++;
    }
    return waiting == 0u || (newest != app->last_probe_status && waiting < DESK_APP_PROBES_WAIT_MOST);
}

void desk_app_push_probe(desk_app *app) {
    guest_console_probed probed;
    if (!desk_app_probe_says_more(app)) return;
    memset(&probed, 0, sizeof probed);
    probed.probe_time_us = desk_app_wall_us(app);
    probed.status = app->last_probe_status;
    desk_app_tell_host(app, GUEST_CONSOLE_PROBED, &probed, sizeof probed);
}

static void desk_app_handle_cl_event(desk_app *app, const evhost_delivery *delivery) {
    if (delivery->head.kind == GUEST_CONSOLELOCK_UNLOCKED) {
        app->last_probe_status = GUEST_CONSOLE_PROBE_FREE;
        app->probe_seen = 1u;
        desk_app_push_probe(app);
        return;
    }
    if (delivery->head.kind == GUEST_CONSOLELOCK_LOCKED && delivery->head.len == sizeof(consolelock_locked)) {
        consolelock_locked rec;
        memcpy(&rec, delivery->payload, sizeof rec);
        app->last_probe_status = rec.reason == CONSOLELOCK_REASON_HELD
                                     ? GUEST_CONSOLE_PROBE_HELD
                                     : GUEST_CONSOLE_PROBE_UNKNOWN;
        app->probe_seen = 1u;
        desk_app_queue_cancel_monitor(app);
        app->mon_number.person = 1u;
        desk_app_push_probe(app);
    }
}

bool desk_app_holds_any(const desk_app *app) {
    return desk_app_keys_any(&app->mon_keys_down) || app->opening.button_down != 0u;
}

uint8_t desk_app_number_key(const desk_app *app, uint16_t mon_key) {
    desk_app_keys chord = {{0u, 0u}};
    desk_app_keys_set(&chord, GUESTMON_KEY_CTRL, true);
    desk_app_keys_set(&chord, GUESTMON_KEY_SHIFT, true);
    bool held = (app->mon_keys_down.words[0] & chord.words[0]) == chord.words[0] &&
                (app->mon_keys_down.words[1] & chord.words[1]) == chord.words[1];
    if (mon_key == GUESTMON_KEY_U && held) return GUEST_NUMBER_KEY_BEGINS;
    uint16_t closing = 0u;
    if (desk_app_map_key(guest_gate_number_close_key(), &closing) && mon_key == closing) return GUEST_NUMBER_KEY_CLOSES;
    if (mon_key == GUESTMON_KEY_ESCAPE) return GUEST_NUMBER_KEY_ESCAPE;
    return GUEST_NUMBER_KEY_OTHER;
}

bool desk_app_half_typed(const desk_app *app) {
    return app != NULL && guest_gate_number_half_typed(&app->mon_number);
}

static bool desk_app_answer_lost(uint32_t reason) {
    return reason == GUESTMON_FAIL_TIMEOUT || reason == GUESTMON_FAIL_CLOSED || reason == GUESTMON_FAIL_NET;
}

static void desk_app_note_key_result(desk_app *app, uint32_t reason) {
    bool done = reason == 0u;
    if (!done) app->mon_number.stopped = 1u;
    if (desk_app_answer_lost(reason)) {
        guest_gate_number_unknown(&app->mon_number);
        return;
    }
    if (app->mon_release.pressed == 0u) return;
    uint8_t kind = desk_app_number_key(app, app->mon_release.code);
    if (done) guest_gate_number_done(&app->mon_number, kind);
    else guest_gate_number_refused(&app->mon_number, kind);
}

static void desk_app_finish_done(desk_app *app) {
    bool was_release = app->mon_release.active != 0u;
    uint8_t kind = app->mon_active_kind;
    guest_input_sent sent = {.request_id = app->mon_active_req_id};
    if (app->mon_active_kind == DESK_MON_BUTTON && app->mon_active_button == 0u) app->opening.button_down = 0u;
    app->mon_active_kind = DESK_MON_NONE;
    desk_app_note_key_result(app, 0u);
    desk_keys_done(&app->mon_keys_down, &app->mon_release);
    if (kind == DESK_MON_RELEASE) app->mon_start_release = 0u;
    if (was_release) app->mon_release.moved_away = kind == DESK_MON_MOVE ? 1u : 0u;
    if (!desk_app_holds_any(app)) app->mon_release_pending = 0u;
    if (!was_release) desk_app_tell_host(app, GUEST_INPUT_SENT, &sent, sizeof sent);
}

static void desk_app_finish_mon_ok(desk_app *app, const evhost_delivery *delivery) {
    if (delivery->head.kind == GUEST_GUESTMON_DONE && app->mon_active_kind != DESK_MON_SHOT) {
        desk_app_finish_done(app);
        return;
    }
    if (delivery->head.kind == GUEST_GUESTMON_SHOT_DONE && delivery->head.len == sizeof(guestmon_shot_done)) {
        guestmon_shot_done shot;
        guest_screen_captured cap = {0};
        memcpy(&shot, delivery->payload, sizeof shot);
        memcpy(cap.hash, shot.hash, sizeof cap.hash);
        cap.byte_len = shot.byte_len; cap.width = app->config.display_width; cap.height = app->config.display_height;
        app->mon_active_kind = DESK_MON_NONE;
        desk_app_tell_host(app, GUEST_SCREEN_CAPTURED, &cap, sizeof cap);
    }
}

static void desk_app_report_shot_failed(desk_app *app, uint32_t reason) {
    guest_screen_failed screen_fail = {.reason = reason};
    desk_app_tell_host(app, GUEST_SCREEN_FAILED, &screen_fail, sizeof screen_fail);
}

static void desk_app_finish_mon_fail(desk_app *app, const evhost_delivery *delivery) {
    guestmon_failed failed;
    uint8_t prev = app->mon_active_kind;
    bool was_release = app->mon_release.active != 0u;
    if (delivery->head.len != sizeof failed) return;
    memcpy(&failed, delivery->payload, sizeof failed);
    app->mon_active_kind = DESK_MON_NONE;
    desk_app_note_key_result(app, failed.reason);
    desk_keys_failed(&app->mon_release);
    if (was_release) return;
    if (prev == DESK_MON_SHOT) { desk_app_report_shot_failed(app, failed.reason); return; }
    if (desk_app_holds_any(app)) app->mon_release_pending = 1u;
    guest_input_failed input_fail = {.request_id = app->mon_active_req_id, .error_code = failed.reason};
    desk_app_tell_host(app, GUEST_INPUT_FAILED, &input_fail, sizeof input_fail);
}

static void desk_app_handle_vm_ev(desk_app *app, const evhost_delivery *delivery) {
    guestmon_vm_event ev_msg;
    guest_vm_event vm_ev = {0};
    memcpy(&ev_msg, delivery->payload, sizeof ev_msg);
    vm_ev.session_num = app->counts.vm_events + 1u;
    vm_ev.kind = ev_msg.kind;
    if (app->counts.vm_events < UINT64_MAX) app->counts.vm_events++;
    desk_app_tell_host(app, GUEST_VM_EVENT, &vm_ev, sizeof vm_ev);
}

static void desk_app_handle_mon_down(desk_app *app, const evhost_delivery *delivery) {
    guestmon_down down;
    guest_monitor_down down_ev = {0};
    memcpy(&down, delivery->payload, sizeof down);
    down_ev.session_num = app->counts.monitor_down_events + 1u;
    down_ev.reason = down.reason;
    if (app->counts.monitor_down_events < UINT64_MAX) app->counts.monitor_down_events++;
    desk_app_queue_cancel_monitor(app);
    app->mon_number.unsure = 1u;
    app->mon_focus = DESK_FOCUS_UNCHECKED;
    app->mon_release.tab_left = 0u;
    app->mon_release.moved_away = 0u;
    if (desk_app_holds_any(app)) app->mon_release_pending = 1u;
    desk_app_tell_host(app, GUEST_MONITOR_DOWN, &down_ev, sizeof down_ev);
}

static void desk_app_handle_mon_state(desk_app *app, const evhost_delivery *delivery) {
    if (delivery->head.kind == GUEST_GUESTMON_UP) {
        guest_monitor_up up_ev = {.session_num = app->counts.monitor_up_events + 1u};
        if (app->counts.monitor_up_events < UINT64_MAX) app->counts.monitor_up_events++;
        if (desk_app_holds_any(app)) app->mon_release_pending = 1u;
        desk_app_tell_host(app, GUEST_MONITOR_UP, &up_ev, sizeof up_ev);
    } else if (delivery->head.kind == GUEST_GUESTMON_DOWN && delivery->head.len == sizeof(guestmon_down)) {
        desk_app_handle_mon_down(app, delivery);
    } else if (delivery->head.kind == GUEST_GUESTMON_VM_EVENT && delivery->head.len == sizeof(guestmon_vm_event)) {
        desk_app_handle_vm_ev(app, delivery);
    }
}

static void desk_app_handle_mon_event(desk_app *app, const evhost_delivery *delivery) {
    if (delivery->head.kind == GUEST_GUESTMON_DONE || delivery->head.kind == GUEST_GUESTMON_SHOT_DONE) {
        desk_app_finish_mon_ok(app, delivery);
    } else if (delivery->head.kind == GUEST_GUESTMON_FAILED) {
        desk_app_finish_mon_fail(app, delivery);
    } else {
        desk_app_handle_mon_state(app, delivery);
    }
}

static bool desk_app_is_consolelock_event(uint16_t kind) {
    return kind == GUEST_CONSOLELOCK_LOCKED || kind == GUEST_CONSOLELOCK_UNLOCKED;
}

static bool desk_app_is_guestmon_event(uint16_t kind) {
    static const uint16_t kinds[6] = {
        GUEST_GUESTMON_DONE, GUEST_GUESTMON_SHOT_DONE, GUEST_GUESTMON_FAILED,
        GUEST_GUESTMON_UP, GUEST_GUESTMON_DOWN, GUEST_GUESTMON_VM_EVENT,
    };
    for (size_t index = 0u; index < sizeof kinds / sizeof kinds[0]; index++) {
        if (kinds[index] == kind) return true;
    }
    return false;
}

bool desk_app_handle_driver(desk_app *app, const evhost_delivery *delivery) {
    uint16_t kind;
    if (app == NULL) return false;
    if (delivery == NULL) return false;
    kind = delivery->head.kind;
    if (desk_app_is_consolelock_event(kind)) {
        desk_app_handle_cl_event(app, delivery);
        return true;
    }
    if (!desk_app_is_guestmon_event(kind)) return false;
    desk_app_handle_mon_event(app, delivery);
    return true;
}
