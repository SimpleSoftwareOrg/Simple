#include <string.h>

#include "apps/desk/app/desk_app.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

static bool desk_app_init_blobs(desk_app *app) {
    static const blobs_kinds rows[1] = {
        {.system = DESK_APP_SYSTEM, .stored_kind = WORK_IO_BLOB_STORED, .stored_only = true},
    };
    blobs_config cfg = {
        .host = &app->host,
        .files = app->config.blob_files,
        .kinds = rows,
        .windows = &app->memory->windows,
        .keep_free_bytes = 0u,
        .kind_count = 1u,
    };
    return blobs_init(&app->blobs_drv, &cfg);
}

static bool desk_app_init_https(desk_app *app) {
    static const https_kinds rows[1] = {
        {.system = DESK_APP_SYSTEM, .answered_kind = WORK_OUTCALL_ANSWERED,
         .stored_kind = WORK_IO_BLOB_STORED},
    };
    https_config cfg = {
        .host = &app->host,
        .transport = app->config.transport,
        .sink = app->config.sink,
        .secrets = &app->secret_store,
        .blobs = &app->blobs_drv,
        .mono = app->config.mono,
        .wall = app->config.wall,
        .kinds = rows,
        .kind_count = 1u,
    };
    return https_init(&app->https_drv, &cfg);
}

static bool desk_app_init_clock(desk_app *app) {
    static const drvclock_binding rows[2] = {
        {.system = DESK_APP_SYSTEM, .tick_kind = WORK_CLOCK_TICK, .wake_kind = WORK_CLOCK_WAKE},
        {.system = DESK_APP_SYSTEM, .tick_kind = GUEST_CLOCK_TICK, .wake_kind = GUEST_CLOCK_WAKE},
    };
    drvclock_config cfg = {
        .host = &app->host,
        .mono = app->config.mono,
        .bindings = rows,
        .binding_count = 2u,
    };
    return drvclock_init(&app->clock_drv, &cfg);
}

static const guestmon_kinds desk_app_guestmon_kinds = {
    .system = DESK_APP_SYSTEM, .move_kind = DESK_APP_SHIM_MOVE,
    .button_kind = DESK_APP_SHIM_BUTTON, .key_kind = DESK_APP_SHIM_KEY,
    .shot_kind = DESK_APP_SHIM_SHOT, .done_kind = DESK_APP_SHIM_DONE,
    .shot_done_kind = DESK_APP_SHIM_SHOT_DONE, .failed_kind = DESK_APP_SHIM_FAILED,
    .up_kind = DESK_APP_SHIM_UP, .down_kind = DESK_APP_SHIM_DOWN,
    .vm_event_kind = DESK_APP_SHIM_VM_EVENT, .blob_stored_kind = WORK_IO_BLOB_STORED,
};

static bool desk_app_init_guestmon(desk_app *app) {
    guestmon_config cfg = {
        .host = desk_app_shim_host(&app->shim), .mono = app->config.mono,
        .port = app->config.qmp, .shots = app->config.shots_files,
        .blob_store = &app->blobs_drv, .kinds = desk_app_guestmon_kinds,
        .socket_path = app->config.socket_path, .shots_dir = app->config.shots_dir,
        .timeout_ms = app->config.qmp_timeout_ms,
    };
    return guestmon_init(&app->guestmon_drv, &cfg);
}

static bool desk_app_init_consolelock(desk_app *app) {
    consolelock_config cfg = {
        .host = desk_app_shim_host(&app->shim),
        .stat_port = app->config.console_stat,
        .kinds = {
            .system = DESK_APP_SYSTEM,
            .probe_kind = DESK_APP_SHIM_CL_PROBE,
            .locked_kind = DESK_APP_SHIM_CL_LOCKED,
            .unlocked_kind = DESK_APP_SHIM_CL_UNLOCKED,
        },
        .lock_path = app->config.lock_path,
        .expected_uid = app->config.lock_uid,
    };
    return consolelock_init(&app->consolelock_drv, &cfg);
}

static const drv_binding desk_app_loop_bindings[DESK_APP_LOOP_BINDINGS] = {
    {.system = DESK_APP_SYSTEM, .kind = WORK_CLOCK_WAKE, .driver = 0u},
    {.system = DESK_APP_SYSTEM, .kind = GUEST_CLOCK_WAKE, .driver = 0u},
    {.system = DESK_APP_SYSTEM, .kind = EV_KIND_STEP_REFUSED, .driver = 0u},
    {.system = DESK_APP_SYSTEM, .kind = WORK_OUTCALL_REQUEST, .driver = 2u},
    {.system = DESK_APP_SYSTEM, .kind = WORK_IO_BLOB_STORED, .driver = 1u},
    {.system = DESK_APP_SYSTEM, .kind = WORK_OUTCALL_ANSWERED, .driver = 2u},
};

static bool desk_app_init_loop(desk_app *app) {
    drv drivers[DESK_APP_LOOP_DRIVERS] = {
        drvclock_driver(&app->clock_drv),
        blobs_driver(&app->blobs_drv),
        https_driver(&app->https_drv),
    };
    drvloop_config cfg = {
        .host = &app->host, .mono = app->config.mono,
        .drivers = drivers, .bindings = desk_app_loop_bindings,
        .driver_count = DESK_APP_LOOP_DRIVERS, .binding_count = DESK_APP_LOOP_BINDINGS,
    };
    return drvloop_init(&app->loop, &cfg);
}

bool desk_app_init_drivers(desk_app *app) {
    if (!desk_app_shim_init(&app->shim)) return false;
    if (!desk_app_init_blobs(app) || !desk_app_init_https(app)) return false;
    if (!desk_app_init_clock(app)) return false;
    if (!desk_app_init_guestmon(app) || !desk_app_init_consolelock(app)) return false;
    app->guestmon_port = guestmon_driver(&app->guestmon_drv);
    app->consolelock_port = consolelock_driver(&app->consolelock_drv);
    evhost_set_blobs(&app->host, blobs_window, &app->blobs_drv);
    return desk_app_init_loop(app);
}

static int64_t desk_app_wall_us(const desk_app *app) {
    ports_wall_time_t now = {0};
    if (app->config.wall.ops == NULL || app->config.wall.ops->now_utc == NULL) {
        return INT64_MIN;
    }
    if (app->config.wall.ops->now_utc(app->config.wall.ctx, &now) != PORTS_WALL_OK) {
        return INT64_MIN;
    }
    if (now.sec < -9223372036853LL || now.sec > 9223372036853LL || now.ms > 999u) {
        return INT64_MIN;
    }
    return now.sec * INT64_C(1000000) + (int64_t)now.ms * INT64_C(1000);
}

static void desk_app_push_probe(desk_app *app) {
    guest_console_probed probed;
    memset(&probed, 0, sizeof probed);
    probed.probe_time_us = desk_app_wall_us(app);
    probed.status = app->last_probe_status;
    (void)desk_app_enqueue_host(app, GUEST_CONSOLE_PROBED, &probed, sizeof probed);
}

static void desk_app_handle_cl_event(desk_app *app, const evinbox_entry *entry) {
    if (entry->kind == DESK_APP_SHIM_CL_UNLOCKED) {
        app->last_probe_status = GUEST_CONSOLE_PROBE_FREE;
        app->probe_seen = 1u;
        desk_app_push_probe(app);
        return;
    }
    if (entry->kind == DESK_APP_SHIM_CL_LOCKED && entry->len == sizeof(consolelock_locked)) {
        consolelock_locked rec;
        memcpy(&rec, entry->payload, sizeof rec);
        app->last_probe_status = rec.reason == CONSOLELOCK_REASON_HELD
                                     ? GUEST_CONSOLE_PROBE_HELD
                                     : GUEST_CONSOLE_PROBE_UNKNOWN;
        app->probe_seen = 1u;
        desk_app_queue_cancel_monitor(app);
        desk_app_push_probe(app);
    }
}

static uint64_t desk_app_key_bit(uint16_t driver_key) {
    return (driver_key == 0u || driver_key > GUESTMON_KEY_CODE_MAX) ? 0u : (UINT64_C(1) << (driver_key - 1u));
}
static void desk_app_clear_active_key(desk_app *app) {
    app->mon_active_key_code = 0u; app->mon_active_key_pressed = 0u;
}
static void desk_app_clear_released_key(desk_app *app) {
    uint64_t bit = desk_app_key_bit(app->mon_active_key_code);
    if (app->mon_active_key_pressed == 0u && (app->mon_keys_down & bit) != 0u) app->mon_keys_down -= bit;
    desk_app_clear_active_key(app);
    if (app->mon_keys_down == 0u) app->mon_release_pending = 0u;
}
static void desk_app_finish_done(desk_app *app) {
    bool was_release = app->mon_release_active != 0u;
    guest_input_sent sent = {.request_id = app->mon_active_req_id};
    app->mon_active_kind = DESK_MON_NONE; app->mon_release_active = 0u;
    desk_app_clear_released_key(app);
    if (!was_release) (void)desk_app_enqueue_host(app, GUEST_INPUT_SENT, &sent, sizeof sent);
}

static void desk_app_finish_mon_ok(desk_app *app, const evinbox_entry *entry) {
    if (entry->kind == DESK_APP_SHIM_DONE && app->mon_active_kind != DESK_MON_SHOT) {
        desk_app_finish_done(app);
        return;
    }
    if (entry->kind == DESK_APP_SHIM_SHOT_DONE && entry->len == sizeof(guestmon_shot_done)) {
        guestmon_shot_done shot;
        guest_screen_captured cap = {0};
        memcpy(&shot, entry->payload, sizeof shot);
        memcpy(cap.hash, shot.hash, sizeof cap.hash);
        cap.byte_len = shot.byte_len; cap.width = app->config.display_width; cap.height = app->config.display_height;
        app->mon_active_kind = DESK_MON_NONE;
        (void)desk_app_enqueue_host(app, GUEST_SCREEN_CAPTURED, &cap, sizeof cap);
    }
}

static void desk_app_finish_mon_fail(desk_app *app, const evinbox_entry *entry) {
    guestmon_failed failed;
    uint8_t prev = app->mon_active_kind;
    bool was_release = app->mon_release_active != 0u;
    if (entry->len != sizeof failed) return;
    memcpy(&failed, entry->payload, sizeof failed);
    app->mon_active_kind = DESK_MON_NONE; app->mon_release_active = 0u;
    desk_app_clear_active_key(app);
    if (was_release) { app->mon_release_pending = 0u; return; }
    if (prev == DESK_MON_SHOT) {
        guest_screen_failed screen_fail = {.reason = failed.reason};
        (void)desk_app_enqueue_host(app, GUEST_SCREEN_FAILED, &screen_fail, sizeof screen_fail); return;
    }
    if (app->mon_keys_down != 0u) app->mon_release_pending = 1u;
    guest_input_failed input_fail = {.request_id = app->mon_active_req_id, .error_code = failed.reason};
    (void)desk_app_enqueue_host(app, GUEST_INPUT_FAILED, &input_fail, sizeof input_fail);
}

static void desk_app_handle_vm_ev(desk_app *app, const evinbox_entry *entry) {
    guestmon_vm_event ev_msg;
    guest_vm_event vm_ev = {0};
    memcpy(&ev_msg, entry->payload, sizeof ev_msg);
    vm_ev.session_num = app->counts.vm_events + 1u;
    vm_ev.kind = ev_msg.kind;
    if (app->counts.vm_events < UINT64_MAX) app->counts.vm_events++;
    (void)desk_app_enqueue_host(app, GUEST_VM_EVENT, &vm_ev, sizeof vm_ev);
}

static void desk_app_handle_mon_down(desk_app *app, const evinbox_entry *entry) {
    guestmon_down down;
    guest_monitor_down down_ev = {0};
    memcpy(&down, entry->payload, sizeof down);
    down_ev.session_num = app->counts.monitor_down_events + 1u;
    down_ev.reason = down.reason;
    if (app->counts.monitor_down_events < UINT64_MAX) app->counts.monitor_down_events++;
    desk_app_queue_cancel_monitor(app);
    if (app->mon_keys_down != 0u) app->mon_release_pending = 1u;
    (void)desk_app_enqueue_host(app, GUEST_MONITOR_DOWN, &down_ev, sizeof down_ev);
}

static void desk_app_handle_mon_state(desk_app *app, const evinbox_entry *entry) {
    if (entry->kind == DESK_APP_SHIM_UP) {
        guest_monitor_up up_ev = {.session_num = app->counts.monitor_up_events + 1u};
        if (app->counts.monitor_up_events < UINT64_MAX) app->counts.monitor_up_events++;
        if (app->mon_keys_down != 0u) app->mon_release_pending = 1u;
        (void)desk_app_enqueue_host(app, GUEST_MONITOR_UP, &up_ev, sizeof up_ev);
    } else if (entry->kind == DESK_APP_SHIM_DOWN && entry->len == sizeof(guestmon_down)) {
        desk_app_handle_mon_down(app, entry);
    } else if (entry->kind == DESK_APP_SHIM_VM_EVENT && entry->len == sizeof(guestmon_vm_event)) {
        desk_app_handle_vm_ev(app, entry);
    }
}

static void desk_app_handle_mon_event(desk_app *app, const evinbox_entry *entry) {
    if (entry->kind == DESK_APP_SHIM_DONE || entry->kind == DESK_APP_SHIM_SHOT_DONE) {
        desk_app_finish_mon_ok(app, entry);
    } else if (entry->kind == DESK_APP_SHIM_FAILED) {
        desk_app_finish_mon_fail(app, entry);
    } else {
        desk_app_handle_mon_state(app, entry);
    }
}

void desk_app_handle_shim(desk_app *app) {
    evinbox_entry entry;
    while (desk_app_shim_pop(&app->shim, &entry)) {
        if (entry.kind == DESK_APP_SHIM_CL_LOCKED || entry.kind == DESK_APP_SHIM_CL_UNLOCKED) {
            desk_app_handle_cl_event(app, &entry);
        } else {
            desk_app_handle_mon_event(app, &entry);
        }
        desk_app_shim_clear(&app->shim);
    }
}

static void desk_app_send_fail_input(desk_app *app, uint64_t req_id, uint32_t code) {
    guest_input_failed fail = {.request_id = req_id, .error_code = code};
    (void)desk_app_enqueue_host(app, GUEST_INPUT_FAILED, &fail, sizeof fail);
}

static bool desk_app_build_mon_move(desk_app *app, const desk_app_mon_req *req,
                                    guestmon_pointer_move *out_move) {
    uint16_t scaled_x = 0u;
    uint16_t scaled_y = 0u;
    if (!desk_app_scale_coord(req->pos_x, app->config.display_width, &scaled_x) ||
        !desk_app_scale_coord(req->pos_y, app->config.display_height, &scaled_y)) {
        if (app->counts.bad_coords < UINT64_MAX) app->counts.bad_coords++;
        desk_app_send_fail_input(app, req->request_id, DESK_APP_ERR_BAD_COORD);
        return false;
    }
    memset(out_move, 0, sizeof *out_move);
    out_move->request_num = app->next_mon_req_num;
    out_move->pos_x = scaled_x;
    out_move->pos_y = scaled_y;
    return true;
}

static bool desk_app_build_mon_key(desk_app *app, const desk_app_mon_req *req,
                                   guestmon_key *out_key) {
    uint16_t mapped = 0u;
    if (!desk_app_map_key(req->key_or_pad, &mapped)) {
        if (app->counts.unmapped_keys < UINT64_MAX) app->counts.unmapped_keys++;
        desk_app_send_fail_input(app, req->request_id, DESK_APP_ERR_UNMAPPED_KEY);
        return false;
    }
    memset(out_key, 0, sizeof *out_key);
    out_key->request_num = app->next_mon_req_num;
    out_key->key_code = mapped;
    out_key->pressed = req->button_or_pressed;
    return true;
}

typedef struct desk_app_mon_msg {
    uint16_t shim_kind;
    uint16_t reserved;
    uint32_t len;
    const void *payload;
} desk_app_mon_msg;

static void desk_app_dispatch_mon_payload(desk_app *app, const desk_app_mon_req *req,
                                          const desk_app_mon_msg *msg) {
    evhost_delivery delivery = {
        .system = DESK_APP_SYSTEM, .again = false,
        .head = {.kind = msg->shim_kind, .len = msg->len}, .payload = msg->payload,
    };
    if (msg->shim_kind == DESK_APP_SHIM_KEY && msg->len == sizeof(guestmon_key)) {
        guestmon_key sent_key;
        memcpy(&sent_key, msg->payload, sizeof sent_key);
        app->mon_active_key_code = sent_key.key_code;
        app->mon_active_key_pressed = sent_key.pressed;
        if (sent_key.pressed != 0u) app->mon_keys_down |= desk_app_key_bit(sent_key.key_code);
    }
    app->mon_active_kind = req->kind;
    app->mon_active_req_id = req->request_id;
    app->mon_active_req_num = app->next_mon_req_num;
    app->next_mon_req_num++;
    if (app->next_mon_req_num == 0u) app->next_mon_req_num = 1u;
    if (app->counts.monitor_sent < UINT64_MAX) app->counts.monitor_sent++;
    (void)app->guestmon_port.take(app->guestmon_port.self, &delivery);
}

static void desk_app_dispatch_button(desk_app *app, const desk_app_mon_req *req) {
    uint8_t pressed = 0u;
    guestmon_button btn;
    desk_app_mon_msg msg;
    if (req->key_or_pad != 0u) pressed = 1u;
    btn = (guestmon_button){.request_num = app->next_mon_req_num,
                            .button = req->button_or_pressed, .pressed = pressed};
    msg = (desk_app_mon_msg){.shim_kind = DESK_APP_SHIM_BUTTON, .len = sizeof btn, .payload = &btn};
    desk_app_dispatch_mon_payload(app, req, &msg);
}

static void desk_app_dispatch_move_or_key(desk_app *app, const desk_app_mon_req *req) {
    desk_app_mon_msg msg;
    if (req->kind == DESK_MON_MOVE) {
        guestmon_pointer_move move;
        if (desk_app_build_mon_move(app, req, &move)) {
            msg = (desk_app_mon_msg){.shim_kind = DESK_APP_SHIM_MOVE, .len = sizeof move, .payload = &move};
            desk_app_dispatch_mon_payload(app, req, &msg);
        }
    } else {
        guestmon_key key_ev;
        if (desk_app_build_mon_key(app, req, &key_ev)) {
            msg = (desk_app_mon_msg){.shim_kind = DESK_APP_SHIM_KEY, .len = sizeof key_ev, .payload = &key_ev};
            desk_app_dispatch_mon_payload(app, req, &msg);
        }
    }
}

static bool desk_app_build_mon_blob_key(desk_app *app, const desk_app_mon_req *req, guestmon_key *out_key) {
    uint32_t blob_bytes = 0u;
    const unsigned char *blob_ptr = blobs_window(&app->blobs_drv, req->blob_hash, &blob_bytes);
    uint16_t desk_key = 0u, mapped = 0u;
    uint8_t pressed = 0u;
    bool found;
    if (blob_ptr == NULL || req->pos_x > blob_bytes || req->pos_y > blob_bytes - req->pos_x) {
        desk_app_send_fail_input(app, req->request_id, DESK_APP_ERR_BLOB_KEY); return false;
    }
    cbind_key_query query = {blob_ptr + req->pos_x, req->pos_y, req->key_index,
                             app->memory->blob_key_scratch, CBIND_JPULL_SCRATCH};
    found = cbind_blob_key_at(&query, &desk_key, &pressed);
    memset(app->memory->blob_key_scratch, 0, CBIND_JPULL_SCRATCH);
    if (!found || !desk_app_map_key(desk_key, &mapped)) {
        desk_app_send_fail_input(app, req->request_id, found ? DESK_APP_ERR_UNMAPPED_KEY : DESK_APP_ERR_BLOB_KEY);
        return false;
    }
    *out_key = (guestmon_key){.request_num = app->next_mon_req_num, .key_code = mapped, .pressed = pressed};
    return true;
}

static void desk_app_dispatch_mon(desk_app *app, const desk_app_mon_req *req) {
    if (req->kind == DESK_MON_MOVE || req->kind == DESK_MON_KEY) {
        desk_app_dispatch_move_or_key(app, req);
    } else if (req->kind == DESK_MON_BLOB_KEY) {
        guestmon_key key_ev;
        if (desk_app_build_mon_blob_key(app, req, &key_ev)) {
            desk_app_mon_msg msg = {.shim_kind = DESK_APP_SHIM_KEY, .len = sizeof key_ev, .payload = &key_ev};
            desk_app_dispatch_mon_payload(app, req, &msg);
        }
    } else if (req->kind == DESK_MON_BUTTON) {
        desk_app_dispatch_button(app, req);
    } else if (req->kind == DESK_MON_SHOT) {
        guestmon_screendump shot = {.request_num = app->next_mon_req_num};
        desk_app_mon_msg msg = {.shim_kind = DESK_APP_SHIM_SHOT, .len = sizeof shot, .payload = &shot};
        desk_app_dispatch_mon_payload(app, req, &msg);
    }
}

static uint16_t desk_app_next_release_key(uint64_t down_mask) {
    for (uint16_t code = 1u; code <= GUESTMON_KEY_CODE_MAX; code++) {
        if ((down_mask & (UINT64_C(1) << (code - 1u))) != 0u) return code;
    }
    return 0u;
}

static bool desk_app_dispatch_release(desk_app *app) {
    uint16_t code = desk_app_next_release_key(app->mon_keys_down);
    guestmon_key key_ev;
    desk_app_mon_req req = {.kind = DESK_MON_KEY};
    desk_app_mon_msg msg;
    if (app->mon_release_pending == 0u || code == 0u) {
        if (code == 0u) app->mon_release_pending = 0u;
        return false;
    }
    if (guestmon_session_state(&app->guestmon_drv) != GUESTMON_ST_READY) return false;
    key_ev = (guestmon_key){.request_num = app->next_mon_req_num, .key_code = code, .pressed = 0u};
    msg = (desk_app_mon_msg){.shim_kind = DESK_APP_SHIM_KEY, .len = sizeof key_ev, .payload = &key_ev};
    app->mon_release_active = 1u;
    desk_app_dispatch_mon_payload(app, &req, &msg);
    return true;
}

void desk_app_step_drivers(desk_app *app, uint32_t away_ms, bool low_space) {
    drv_turn turn = {.wait_ms = 0u, .away_ms = away_ms, .starts = evhost_starts(&app->host),
                     .accept = true, .low_space = low_space};
    desk_media_run_pending_stage(app);
    app->consolelock_port.turn(app->consolelock_port.self, &turn);
    desk_app_handle_shim(app);
    if (desk_app_host_locked(app)) {
        desk_app_queue_cancel_monitor(app);
    } else if (!guestmon_in_flight(&app->guestmon_drv) && !desk_app_dispatch_release(app) && app->mon_count > 0u) {
        desk_app_mon_req req = app->mon_q[app->mon_head];
        app->mon_head = (app->mon_head + 1u) % DESK_APP_QUEUE_CAP;
        app->mon_count--;
        desk_app_dispatch_mon(app, &req);
    }
    app->guestmon_port.turn(app->guestmon_port.self, &turn);
    desk_app_handle_shim(app);
}

static void desk_app_run_probe(desk_app *app) {
    consolelock_probe probe = {.probe_num = app->next_probe_num};
    evhost_delivery delivery = {
        .system = DESK_APP_SYSTEM,
        .again = false,
        .head = {.kind = DESK_APP_SHIM_CL_PROBE, .len = sizeof probe},
        .payload = (const unsigned char *)&probe,
    };
    app->next_probe_num++;
    if (app->next_probe_num == 0u) app->next_probe_num = 1u;
    if (app->counts.probe_runs < UINT64_MAX) app->counts.probe_runs++;
    (void)app->consolelock_port.take(app->consolelock_port.self, &delivery);
    desk_app_handle_shim(app);
}

static void desk_app_push_ticks(desk_app *app) {
    desk_app_run_probe(app);
    if (app->probe_seen != 0u) desk_app_push_probe(app);
}

static uint32_t desk_app_sec_of(uint64_t elapsed_s) {
    uint32_t out = 0u;
    if (elapsed_s > UINT32_MAX) return UINT32_MAX;
    memcpy(&out, &elapsed_s, sizeof out);
    return out;
}

void desk_app_step_clock(desk_app *app) {
    uint64_t now_ms = app->config.mono.ops->now_ms(app->config.mono.ctx);
    uint32_t new_s;
    if (now_ms < app->tick_last_ms) now_ms = app->tick_last_ms;
    if (app->clock_started == 0u) {
        app->clock_started = 1u;
        app->tick_origin_ms = now_ms;
        app->tick_last_ms = now_ms;
        app->tick_last_s = 0u;
        desk_app_run_probe(app);
        return;
    }
    app->tick_last_ms = now_ms;
    new_s = desk_app_sec_of((now_ms - app->tick_origin_ms) / 1000u);
    if (new_s <= app->tick_last_s) return;
    desk_app_push_ticks(app);
    app->tick_last_s = new_s;
}
