#include <string.h>

#include "apps/desk/app/desk_app.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/desk/guest/input/input.h"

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
    https_config cfg = {
        .host = &app->host,
        .transport = app->config.transport,
        .sink = app->config.sink,
        .secrets = &app->secret_store,
        .blobs = &app->blobs_drv,
        .mono = app->config.mono,
        .wall = app->config.wall,
        .kinds = &app->https_row,
        .kind_count = 1u,
    };
    app->https_row = desk_app_https_row();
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
    .system = DESK_APP_SYSTEM, .move_kind = GUEST_GUESTMON_POINTER_MOVE,
    .button_kind = GUEST_GUESTMON_BUTTON, .key_kind = GUEST_GUESTMON_KEY,
    .shot_kind = GUEST_GUESTMON_SCREENDUMP, .done_kind = GUEST_GUESTMON_DONE,
    .shot_done_kind = GUEST_GUESTMON_SHOT_DONE, .failed_kind = GUEST_GUESTMON_FAILED,
    .up_kind = GUEST_GUESTMON_UP, .down_kind = GUEST_GUESTMON_DOWN,
    .vm_event_kind = GUEST_GUESTMON_VM_EVENT, .blob_stored_kind = WORK_IO_BLOB_STORED,
    .release_kind = GUEST_GUESTMON_RELEASE,
};

static bool desk_app_init_guestmon(desk_app *app) {
    guestmon_config cfg = {
        .host = &app->host, .mono = app->config.mono,
        .port = app->config.qmp, .shots = app->config.shots_files,
        .blob_store = &app->blobs_drv, .kinds = desk_app_guestmon_kinds,
        .socket_path = app->config.socket_path, .shots_dir = app->config.shots_dir,
        .shots_reader = app->config.shots_reader,
        .shot_width = app->config.display_width, .shot_height = app->config.display_height,
        .timeout_ms = app->config.qmp_timeout_ms,
    };
    return guestmon_init(&app->guestmon_drv, &cfg);
}

static bool desk_app_init_framecheck(desk_app *app) {
    framecheck_config cfg = {
        .host = &app->host,
        .blob = blobs_window,
        .blob_context = &app->blobs_drv,
        .kinds = {
            .system = DESK_APP_SYSTEM,
            .wanted_kind = WORK_FRAMECHECK_WANTED,
            .done_kind = WORK_FRAMECHECK_DONE,
            .reserved = 0u,
        },
    };
    return framecheck_init(&app->framecheck_drv, &cfg);
}

static bool desk_app_init_consolelock(desk_app *app) {
    consolelock_config cfg = {
        .host = &app->host,
        .stat_port = app->config.console_stat,
        .kinds = {
            .system = DESK_APP_SYSTEM,
            .probe_kind = GUEST_CONSOLELOCK_PROBE,
            .locked_kind = GUEST_CONSOLELOCK_LOCKED,
            .unlocked_kind = GUEST_CONSOLELOCK_UNLOCKED,
        },
        .lock_path = app->config.lock_path,
        .expected_uid = app->config.lock_uid,
    };
    return consolelock_init(&app->consolelock_drv, &cfg);
}

static bool desk_app_init_pages(desk_app *app) {
    desk_pages_port port = {
        .host = &app->host, .mono = app->config.mono, .sys = app->config.reader_sys,
        .sys_context = app->config.reader_context, .socket_path = app->config.reader_socket, .system = DESK_APP_SYSTEM,
    };
    app->memory->pages.ready = false;
    return port.socket_path.len == 0u || desk_pages_init(&app->memory->pages, &port);
}

static bool desk_app_init_loop(desk_app *app) {
    drv drivers[DESK_APP_LOOP_DRIVERS] = {
        drvclock_driver(&app->clock_drv),
        blobs_driver(&app->blobs_drv),
        https_driver(&app->https_drv),
        framecheck_driver(&app->framecheck_drv),
        pageread_driver(&app->memory->pages.reader),
    };
    drv_binding bindings[DESK_APP_LOOP_BINDINGS_MOST];
    uint16_t count = desk_app_fill_bindings(app, bindings);
    drvloop_config cfg = {
        .host = &app->host, .mono = app->config.mono,
        .drivers = drivers, .bindings = bindings,
        .driver_count = app->memory->pages.ready ? DESK_APP_LOOP_DRIVERS : DESK_APP_LOOP_DRIVERS - 1u, .binding_count = count,
    };
    return drvloop_init(&app->loop, &cfg);
}

bool desk_app_init_drivers(desk_app *app) {
    if (!desk_app_init_blobs(app) || !desk_app_init_https(app)) return false;
    if (!desk_app_init_clock(app)) return false;
    if (!desk_app_init_guestmon(app) || !desk_app_init_consolelock(app)) return false;
    if (!desk_app_init_framecheck(app) || !desk_app_init_pages(app)) return false;
    app->guestmon_port = guestmon_driver(&app->guestmon_drv);
    app->consolelock_port = consolelock_driver(&app->consolelock_drv);
    evhost_set_blobs(&app->host, blobs_window, &app->blobs_drv);
    return desk_app_init_loop(app);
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
    uint16_t driver_kind;
    uint16_t reserved;
    uint32_t len;
    const void *payload;
} desk_app_mon_msg;

static void desk_app_note_sent_key(desk_app *app, const desk_app_mon_msg *msg) {
    guestmon_key sent_key;
    memcpy(&sent_key, msg->payload, sizeof sent_key);
    if (sent_key.pressed != 0u) guest_gate_number_pressed(&app->mon_number, desk_app_number_key(app, sent_key.key_code));
    desk_keys_sent(&app->mon_keys_down, &app->mon_release, sent_key.key_code, sent_key.pressed);
}

static void desk_app_dispatch_mon_payload(desk_app *app, const desk_app_mon_req *req,
                                          const desk_app_mon_msg *msg) {
    evhost_delivery delivery = {
        .system = DESK_APP_SYSTEM, .again = false,
        .head = {.kind = msg->driver_kind, .len = msg->len}, .payload = msg->payload,
    };
    if (msg->driver_kind == GUEST_GUESTMON_KEY && msg->len == sizeof(guestmon_key)) desk_app_note_sent_key(app, msg);
    app->mon_active_kind = req->kind;
    app->mon_active_req_id = req->request_id;
    app->mon_active_req_num = app->next_mon_req_num;
    app->next_mon_req_num++;
    if (app->next_mon_req_num == 0u) app->next_mon_req_num = 1u;
    if (app->counts.monitor_sent < UINT64_MAX) app->counts.monitor_sent++;
    (void)app->guestmon_port.take(app->guestmon_port.self, &delivery);
}

static void desk_app_dispatch_button(desk_app *app, const desk_app_mon_req *req) {
    uint8_t pressed = req->key_or_pad != 0u ? 1u : 0u;
    guestmon_button btn = {.request_num = app->next_mon_req_num, .button = req->button_or_pressed, .pressed = pressed};
    desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_BUTTON, .len = sizeof btn, .payload = &btn};
    if (pressed != 0u) app->opening.button_down = req->button_or_pressed;
    app->mon_active_button = pressed;
    desk_app_dispatch_mon_payload(app, req, &msg);
}

static void desk_app_dispatch_move_or_key(desk_app *app, const desk_app_mon_req *req) {
    desk_app_mon_msg msg;
    if (req->kind == DESK_MON_MOVE) {
        guestmon_pointer_move move;
        if (desk_app_build_mon_move(app, req, &move)) {
            msg = (desk_app_mon_msg){.driver_kind = GUEST_GUESTMON_POINTER_MOVE, .len = sizeof move, .payload = &move};
            desk_app_dispatch_mon_payload(app, req, &msg);
        }
    } else {
        guestmon_key key_ev;
        if (desk_app_build_mon_key(app, req, &key_ev)) {
            msg = (desk_app_mon_msg){.driver_kind = GUEST_GUESTMON_KEY, .len = sizeof key_ev, .payload = &key_ev};
            desk_app_dispatch_mon_payload(app, req, &msg);
        }
    }
}

uint32_t desk_app_blob_desk_key(desk_app *app, const desk_app_mon_req *req, uint16_t *out_key, uint8_t *out_pressed) {
    uint32_t blob_bytes = 0u; const unsigned char *blob_ptr = NULL;
    bool found;
    if (!desk_app_resolve_blob_source(app, req, &blob_ptr, &blob_bytes) ||
        req->pos_x > blob_bytes || req->pos_y > blob_bytes - req->pos_x) {
        return DESK_APP_ERR_BLOB_KEY;
    }
    cbind_key_query query = {blob_ptr + req->pos_x, req->pos_y, req->key_index, app->memory->blob_key_scratch, CBIND_JPULL_SCRATCH};
    found = cbind_blob_key_at(&query, out_key, out_pressed);
    memset(app->memory->blob_key_scratch, 0, CBIND_JPULL_SCRATCH);
    return found && guest_gate_file_key_allowed(*out_key) ? DESK_APP_ERR_NONE : DESK_APP_ERR_BLOB_KEY;
}

static bool desk_app_build_mon_blob_key(desk_app *app, const desk_app_mon_req *req, guestmon_key *out_key) {
    uint16_t desk_key = 0u, mapped = 0u;
    uint8_t pressed = 0u;
    uint32_t error = desk_app_blob_desk_key(app, req, &desk_key, &pressed);
    if (error == DESK_APP_ERR_NONE && !desk_app_map_key(desk_key, &mapped)) error = DESK_APP_ERR_UNMAPPED_KEY;
    if (error != DESK_APP_ERR_NONE) {
        desk_app_send_fail_input(app, req->request_id, error);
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
            desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_KEY, .len = sizeof key_ev, .payload = &key_ev};
            desk_app_dispatch_mon_payload(app, req, &msg);
        }
    } else if (req->kind == DESK_MON_BUTTON) {
        desk_app_dispatch_button(app, req);
    } else if (req->kind == DESK_MON_SHOT) {
        guestmon_screendump shot = {.request_num = app->next_mon_req_num};
        desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_SCREENDUMP, .len = sizeof shot, .payload = &shot};
        desk_app_dispatch_mon_payload(app, req, &msg);
    }
}

static desk_app_mon_req desk_app_take_mon(desk_app *app) {
    desk_app_mon_req req = app->mon_q[app->mon_head];
    app->mon_head = (app->mon_head + 1u) % DESK_APP_QUEUE_CAP;
    app->mon_count--;
    return req;
}

void desk_app_fail_head(desk_app *app, uint32_t error_code) {
    desk_app_mon_req head = desk_app_take_mon(app);
    app->mon_word.state = DESK_WORD_NONE;
    desk_app_send_fail_input(app, head.request_id, error_code);
}

static void desk_app_send_release(desk_app *app, uint16_t code) {
    uint8_t pressed = 0u;
    bool on_field = app->mon_focus == DESK_FOCUS_ON_FIELD;
    uint16_t sent = desk_keys_release_with(&app->mon_release, code, on_field, &pressed);
    guestmon_key key_ev = {.request_num = app->next_mon_req_num, .key_code = sent, .pressed = pressed};
    desk_app_mon_req req = {.kind = DESK_MON_KEY};
    desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_KEY, .len = sizeof key_ev, .payload = &key_ev};
    desk_app_dispatch_mon_payload(app, &req, &msg);
}

static void desk_app_send_button_up(desk_app *app) {
    guestmon_button button = {.request_num = app->next_mon_req_num, .button = app->opening.button_down, .pressed = 0u};
    desk_app_mon_req req = {.kind = DESK_MON_BUTTON};
    app->mon_active_button = 0u;
    desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_BUTTON, .len = sizeof button, .payload = &button};
    app->mon_release.active = 1u;
    desk_app_dispatch_mon_payload(app, &req, &msg);
}

static void desk_app_send_step_away(desk_app *app) {
    guestmon_pointer_move move = {.request_num = app->next_mon_req_num, .pos_x = GUESTMON_NEUTRAL_X, .pos_y = GUESTMON_NEUTRAL_Y};
    desk_app_mon_req req = {.kind = DESK_MON_MOVE};
    desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_POINTER_MOVE, .len = sizeof move, .payload = &move};
    app->mon_release.active = 1u;
    desk_app_dispatch_mon_payload(app, &req, &msg);
}

static void desk_app_send_start_release(desk_app *app) {
    guestmon_release wanted = {.request_num = app->next_mon_req_num,
                               .keep_space = desk_app_keys_any(&app->mon_keys_down) ? 1u : 0u};
    desk_app_mon_req req = {.kind = DESK_MON_RELEASE};
    desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_RELEASE, .len = sizeof wanted, .payload = &wanted};
    app->mon_release.active = 1u;
    desk_app_dispatch_mon_payload(app, &req, &msg);
}

static bool desk_app_release_is_stuck(desk_app *app) {
    if (app->mon_count == 0u || app->mon_q[app->mon_head].kind == DESK_MON_SHOT) return false;
    desk_app_fail_head(app, DESK_APP_ERR_STUCK_KEY);
    return true;
}

static bool desk_app_dispatch_start_release(desk_app *app) {
    if (app->mon_release.refused >= DESK_APP_RELEASE_TRIES) return desk_app_release_is_stuck(app);
    if (guestmon_session_state(&app->guestmon_drv) == GUESTMON_ST_READY) desk_app_send_start_release(app);
    return true;
}

static bool desk_app_dispatch_release(desk_app *app) {
    if (app->mon_start_release != 0u) return desk_app_dispatch_start_release(app);
    uint16_t code = desk_keys_next(&app->mon_keys_down);
    if (code == 0u && app->opening.button_down == 0u) app->mon_release_pending = 0u;
    if (app->mon_release_pending == 0u) return false;
    if (app->mon_release.refused < DESK_APP_RELEASE_TRIES &&
        guestmon_session_state(&app->guestmon_drv) == GUESTMON_ST_READY) {
        if (code != 0u) desk_app_send_release(app, code);
        else if (app->mon_release.moved_away == 0u) desk_app_send_step_away(app);
        else desk_app_send_button_up(app);
        return true;
    }
    return desk_app_release_is_stuck(app);
}

static bool desk_app_refuse_elsewhere(desk_app *app) {
    if (app->mon_focus != DESK_FOCUS_ELSEWHERE || app->mon_count == 0u || desk_app_keys_any(&app->mon_keys_down) ||
        (app->mon_q[app->mon_head].kind != DESK_MON_KEY && app->mon_q[app->mon_head].kind != DESK_MON_BLOB_KEY)) {
        return false;
    }
    desk_app_fail_head(app, DESK_APP_ERR_FOCUS_ELSEWHERE);
    return true;
}

static bool desk_app_close_number(desk_app *app) {
    if (!guest_gate_closing_escape_allowed(&app->mon_number) || desk_app_keys_any(&app->mon_keys_down) ||
        guestmon_session_state(&app->guestmon_drv) != GUESTMON_ST_READY) {
        return false;
    }
    guestmon_key key_ev = {.request_num = app->next_mon_req_num, .key_code = GUESTMON_KEY_ESCAPE, .pressed = 1u};
    desk_app_mon_req req = {.kind = DESK_MON_KEY};
    desk_app_mon_msg msg = {.driver_kind = GUEST_GUESTMON_KEY, .len = sizeof key_ev, .payload = &key_ev};
    app->mon_release.active = 1u;
    app->mon_release_pending = 1u;
    desk_app_dispatch_mon_payload(app, &req, &msg);
    return true;
}

const input_state *desk_app_input_state(const desk_app *app) {
    uint32_t bytes = 0u;
    const input_state *input = desk_app_selector_state(app, app->sel_input, &bytes);
    return bytes == sizeof *input ? input : NULL;
}

static bool desk_app_input_settled(const desk_app *app) {
    return app->bridge_count == 0u && app->host_count == 0u && !evhost_has_input(&app->host);
}

static bool desk_app_part_is_live(const desk_app_mon_req *part, const input_state *input) {
    return part->kind == DESK_MON_SHOT || (input->active_kind != INPUT_ACTIVE_IDLE && input->last_request_id == part->request_id);
}

static void desk_app_drop_ended_parts(desk_app *app, const input_state *input) {
    for (uint32_t left = app->mon_count; left > 0u; left--) {
        desk_app_mon_req part = desk_app_take_mon(app);
        if (desk_app_part_is_live(&part, input)) {
            (void)desk_app_enqueue_mon(app, &part);
        } else {
            app->mon_word.state = DESK_WORD_NONE;
            app->counts.monitor_cancelled++;
        }
    }
}

static bool desk_app_part_waits(desk_app *app) {
    const input_state *input = desk_app_input_state(app);
    if (app->input_end_pending == 0u) return false;
    if (input == NULL || !desk_app_input_settled(app)) return true;
    app->input_end_pending = 0u;
    desk_app_drop_ended_parts(app, input);
    return false;
}

static bool desk_app_input_rests(desk_app *app) {
    static const guest_input_end_wanted end = {{0}};
    const input_state *input = desk_app_input_state(app);
    bool under_way = app->mon_active_kind != DESK_MON_NONE && app->mon_release.active == 0u;
    if (under_way || app->input_end_pending != 0u || !desk_app_input_settled(app) || input == NULL) return false;
    if (input->active_kind == INPUT_ACTIVE_IDLE) return true;
    (void)desk_app_enqueue_host(app, GUEST_INPUT_END_WANTED, &end, sizeof end);
    return false;
}

static void desk_app_step_opening(desk_app *app) {
    work_page_released released;
    work_page_link_written written;
    if (app->mon_start_release == 0u && desk_opening_released(&app->opening, &app->mon_keys_down, &released) &&
        desk_app_input_rests(app) && desk_app_enqueue_host(app, WORK_PAGE_RELEASED, &released, sizeof released)) {
        app->opening.release_wanted = 0u;
    }
    if (desk_opening_link(&app->opening, &app->config.link, &app->memory->pages.loaded, &written)) {
        (void)desk_app_enqueue_host(app, WORK_PAGE_LINK_WRITTEN, &written, sizeof written);
    }
}

void desk_app_step_drivers(desk_app *app, uint32_t away_ms, bool low_space) {
    drv_turn turn = {.wait_ms = 0u, .away_ms = away_ms, .starts = evhost_starts(&app->host),
                     .accept = true, .low_space = low_space};
    desk_media_run_pending_stage(app);
    desk_app_step_opening(app);
    app->consolelock_port.turn(app->consolelock_port.self, &turn);
    if (desk_app_host_locked(app)) {
        desk_app_queue_cancel_monitor(app);
        app->mon_number.person = 1u;
    } else if (!guestmon_in_flight(&app->guestmon_drv) && !desk_app_dispatch_release(app) &&
               !desk_app_close_number(app) && !desk_app_part_waits(app) &&
               !desk_app_refuse_elsewhere(app) &&
               !desk_app_word_holds(app) && app->mon_count > 0u) {
        desk_app_mon_req req = desk_app_take_mon(app);
        desk_app_dispatch_mon(app, &req);
    }
    app->guestmon_port.turn(app->guestmon_port.self, &turn);
}

static void desk_app_run_probe(desk_app *app) {
    consolelock_probe probe = {.probe_num = app->next_probe_num};
    evhost_delivery delivery = {
        .system = DESK_APP_SYSTEM,
        .again = false,
        .head = {.kind = GUEST_CONSOLELOCK_PROBE, .len = sizeof probe},
        .payload = (const unsigned char *)&probe,
    };
    app->next_probe_num++;
    if (app->next_probe_num == 0u) app->next_probe_num = 1u;
    if (app->counts.probe_runs < UINT64_MAX) app->counts.probe_runs++;
    (void)app->consolelock_port.take(app->consolelock_port.self, &delivery);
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
