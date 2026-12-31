#include <string.h>

#include "apps/desk/app/desk_app.h"
#include "systems/desk/guest/input/input.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/url/url.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/desk/system/desk_system.h"

static const ev_system *const desk_app_systems[1] = {&desk_system};


static uint16_t desk_app_catalog_kind(const ev_catalog *catalog, const ev_entry *entry) {
    uint32_t value;
    uint16_t kind = 0u;
    if (catalog == NULL || catalog->entries == NULL) return 0u;
    for (uint16_t index = 0u; index < catalog->entry_count && index < EV_SCOPE_KINDS; index++) {
        if (catalog->entries[index] != entry) continue;
        value = (uint32_t)catalog->scope * (uint32_t)EV_SCOPE_KINDS + (uint32_t)index;
        if (value > UINT16_MAX) return 0u;
        memcpy(&kind, &value, sizeof kind);
        return kind;
    }
    return 0u;
}

uint16_t desk_app_kind_of(const ev_entry *entry) {
    for (uint16_t part = 0u; part < desk_system.subsystem_count; part++) {
        uint16_t found = desk_app_catalog_kind(desk_system.subsystems[part].catalog, entry);
        if (found != 0u) return found;
    }
    return desk_app_catalog_kind(desk_system.foreign, entry);
}

https_kinds desk_app_https_row(void) {
    https_kinds row = {.system = DESK_APP_SYSTEM, .answered_kind = WORK_OUTCALL_ANSWERED,
                       .stored_kind = WORK_IO_BLOB_STORED};
    uint16_t request = desk_app_kind_of(&outcall_request_blobs_entry);
    uint16_t answer = desk_app_kind_of(&outcall_answered_blobs_entry);
    if (request != 0u && answer != 0u) {
        row.blob_request_kind = request;
        row.blob_answered_kind = answer;
    }
    request = desk_app_kind_of(&outcall_request_headers_entry);
    answer = desk_app_kind_of(&outcall_answered_headers_entry);
    if (request != 0u && answer != 0u) {
        row.header_request_kind = request;
        row.header_answered_kind = answer;
    }
    return row;
}

static const drv_binding desk_app_loop_bindings[DESK_APP_LOOP_BINDINGS] = {
    {.system = DESK_APP_SYSTEM, .kind = WORK_CLOCK_WAKE, .driver = DESK_APP_DRIVER_CLOCK},
    {.system = DESK_APP_SYSTEM, .kind = GUEST_CLOCK_WAKE, .driver = DESK_APP_DRIVER_CLOCK},
    {.system = DESK_APP_SYSTEM, .kind = EV_KIND_STEP_REFUSED, .driver = DESK_APP_DRIVER_CLOCK},
    {.system = DESK_APP_SYSTEM, .kind = WORK_OUTCALL_REQUEST, .driver = DESK_APP_DRIVER_HTTPS},
    {.system = DESK_APP_SYSTEM, .kind = WORK_IO_BLOB_STORED, .driver = DESK_APP_DRIVER_BLOBS},
    {.system = DESK_APP_SYSTEM, .kind = WORK_OUTCALL_ANSWERED, .driver = DESK_APP_DRIVER_HTTPS},
    {.system = DESK_APP_SYSTEM, .kind = WORK_FRAMECHECK_WANTED, .driver = DESK_APP_DRIVER_FRAMECHECK},
};

static uint16_t desk_app_bind_pages(drv_binding *bindings, uint16_t count) {
    bindings[count] = (drv_binding){.system = DESK_APP_SYSTEM, .kind = WORK_PAGE_ASKED, .driver = DESK_APP_DRIVER_PAGES};
    count++;
    bindings[count] = (drv_binding){.system = DESK_APP_SYSTEM, .kind = WORK_PAGE_STOPPED, .driver = DESK_APP_DRIVER_PAGES};
    count++;
    return count;
}

uint16_t desk_app_fill_bindings(const desk_app *app, drv_binding *bindings) {
    uint16_t count = 0u;
    for (uint16_t index = 0u; index < DESK_APP_LOOP_BINDINGS; index++) {
        bindings[count] = desk_app_loop_bindings[index];
        count++;
    }
    if (app->https_row.blob_request_kind != 0u) {
        bindings[count] = (drv_binding){.system = DESK_APP_SYSTEM, .kind = app->https_row.blob_request_kind,
                                        .driver = DESK_APP_DRIVER_HTTPS};
        count++;
    }
    if (app->https_row.header_request_kind != 0u) {
        bindings[count] = (drv_binding){.system = DESK_APP_SYSTEM, .kind = app->https_row.header_request_kind,
                                        .driver = DESK_APP_DRIVER_HTTPS};
        count++;
    }
    return app->memory->pages.ready ? desk_app_bind_pages(bindings, count) : count;
}

const ev_application desk_application = {
    .name = "desk",
    .systems = desk_app_systems,
    .system_count = 1u,
    .routes = NULL,
    .route_count = 0u,
};

static bool desk_app_kfs_ok(ports_kfs_t files) {
    return files.ops != NULL && files.ops->read_all != NULL && files.ops->replace != NULL &&
           files.ops->append_sync != NULL && files.ops->list != NULL && files.ops->remove != NULL &&
           files.ops->free_bytes != NULL && files.ops->read_at != NULL;
}

static bool desk_app_base_ports_ok(const desk_app_config *cfg) {
    if (!desk_app_kfs_ok(cfg->data_files) || !desk_app_kfs_ok(cfg->blob_files)) return false;
    if (!desk_app_kfs_ok(cfg->shots_files) || cfg->creds_dir.ops == NULL) return false;
    if (cfg->shots_reader.ops == NULL || cfg->shots_reader.ops->read_once == NULL) return false;
    if (cfg->creds_dir.ops->read_all == NULL || cfg->lock.ops == NULL) return false;
    return cfg->lock.ops->acquire != NULL && cfg->lock.ops->release != NULL;
}

static bool desk_app_transport_ok(const https_transport *transport) {
    return transport->ops != NULL && transport->ops->exchange != NULL;
}

static bool desk_app_ports_ok(const desk_app_config *cfg) {
    if (!desk_app_base_ports_ok(cfg) || cfg->mono.ops == NULL || cfg->wall.ops == NULL) {
        return false;
    }
    if (cfg->mono.ops->now_ms == NULL || cfg->wall.ops->now_utc == NULL) return false;
    if (cfg->random.ops == NULL || cfg->random.ops->fill == NULL) return false;
    return cfg->qmp.ops != NULL && cfg->console_stat.ops != NULL && desk_app_transport_ok(&cfg->transport);
}

static bool desk_app_secrets_names_ok(const desk_app_config *cfg) {
    if (!desk_app_secret_name_ok(cfg->club_secret_name) ||
        !desk_app_secret_name_ok(cfg->verifier_secret_name)) {
        return false;
    }
    if (cfg->club_secret_name.len == cfg->verifier_secret_name.len &&
        memcmp(cfg->club_secret_name.ptr, cfg->verifier_secret_name.ptr,
               cfg->club_secret_name.len) == 0) {
        return false;
    }
    return true;
}

static bool desk_app_paths_ok(const desk_app_config *cfg) {
    if (cfg->event_file_name.len == 0u || cfg->event_file_name.len > RAWFILE_MAX_NAME_BYTES ||
        cfg->creds_file.len == 0u || cfg->lock_key.len == 0u) {
        return false;
    }
    return cfg->socket_path.len > 0u && cfg->socket_path.len <= QMP_SOCKET_PATH_MAX &&
           cfg->shots_dir.len > 0u && cfg->shots_dir.len <= GUESTMON_DIR_MAX &&
           cfg->lock_path.len > 0u && cfg->lock_path.len <= CONSOLELOCK_PATH_MAX;
}

static bool desk_app_limits_ok(const desk_app_config *cfg) {
    if (cfg->display_width == 0u || cfg->display_width > GUEST_FRAME_DIM_MAX) return false;
    if (cfg->display_height == 0u || cfg->display_height > GUEST_FRAME_DIM_MAX) return false;
    if (cfg->verifier_timeout_s == 0u || cfg->verifier_timeout_s > DESK_APP_VERIFIER_TIMEOUT_MAX_S) {
        return false;
    }
    if (cfg->qmp_timeout_ms == 0u) return true;
    return cfg->qmp_timeout_ms >= GUESTMON_TIMEOUT_MIN_MS &&
           cfg->qmp_timeout_ms <= GUESTMON_TIMEOUT_MAX_MS;
}

static bool desk_app_config_ok(const desk_app_config *cfg) {
    if (cfg == NULL || !desk_app_ports_ok(cfg) || !desk_app_secrets_names_ok(cfg)) return false;
    if (!desk_app_paths_ok(cfg) || !http_host_valid(cfg->club_host)) return false;
    return desk_app_limits_ok(cfg);
}

static void desk_app_copy_secret_names(desk_app *app, const desk_app_config *cfg) {
    memcpy(app->club_secret, cfg->club_secret_name.ptr, cfg->club_secret_name.len);
    app->club_secret[cfg->club_secret_name.len] = '\0';
    app->club_secret_len = cfg->club_secret_name.len;
    app->config.club_secret_name = (core_str_t){app->club_secret, app->club_secret_len};
    memcpy(app->verifier_secret, cfg->verifier_secret_name.ptr, cfg->verifier_secret_name.len);
    app->verifier_secret[cfg->verifier_secret_name.len] = '\0';
    app->verifier_secret_len = cfg->verifier_secret_name.len;
    app->config.verifier_secret_name = (core_str_t){app->verifier_secret, app->verifier_secret_len};
}

static bool desk_app_load_secrets(desk_app *app) {
    core_buf_t why;
    core_str_t club_val;
    core_str_t verifier_val;
    if (!core_buf_init(&why, app->creds_why, sizeof app->creds_why)) return false;
    if (secrets_load(&app->secret_store, app->config.creds_dir, app->config.creds_file, &why) != SECRETS_OK) {
        return false;
    }
    club_val = secrets_for_host(&app->secret_store, app->config.club_secret_name, app->config.club_host);
    verifier_val = secrets_local(&app->secret_store, app->config.verifier_secret_name);
    if (club_val.len == 0u ||
        (verifier_val.len == 0u &&
         secrets_for_host(&app->secret_store, app->config.verifier_secret_name, app->config.club_host).len != 0u)) {
        secrets_forget(&app->secret_store);
        return false;
    }
    return true;
}

static void desk_app_lookup_selectors(desk_app *app) {
    app->sel_input = evhost_selector(&app->host, DESK_APP_SYSTEM, "guest.input");
    app->sel_screen = evhost_selector(&app->host, DESK_APP_SYSTEM, "guest.screen");
    app->sel_gate = evhost_selector(&app->host, DESK_APP_SYSTEM, "guest.guest_gate");
    app->sel_console = evhost_selector(&app->host, DESK_APP_SYSTEM, "guest.console_lock");
    app->sel_run = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.run");
    app->sel_verify = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.verify");
    app->sel_evidence = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.evidence");
    app->sel_site_rest = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.site_rest");
    app->sel_club_calls = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.club_calls");
    app->sel_content_bind = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.content_bind");
}

static void desk_app_mark_framecheck_kinds(desk_app *app) {
    for (uint32_t index = 0u; index < DESK_APP_PLAN_KINDS; index++) {
        evplan_kind *row = &app->memory->kinds[index];
        if (row->entry == &framecheck_wanted_entry) {
            row->flags |= EVPLAN_INPUT;
            row->flags |= EVPLAN_OUTLET;
        } else if (row->entry == &framecheck_done_entry) {
            row->flags |= EVPLAN_INPUT;
        }
    }
}

static bool desk_app_outlet(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    return desk_app_deliver(outlet->context, delivery);
}

static evhost_rc desk_app_open_host(desk_app *app) {
    evhost_config host_cfg;
    if (!desk_system_bind(&app->memory->sys_binding, DESK_APP_SYSTEM + 1u)) return EVHOST_ARG;
    app->memory->bound_systems[0] = &app->memory->sys_binding.system;
    app->memory->bound_app = (ev_application){.name = "desk", .systems = app->memory->bound_systems, .system_count = 1u};
    host_cfg = (evhost_config){
        .application = &app->memory->bound_app, .files = app->config.data_files,
        .file_name = app->config.event_file_name, .lock = app->config.lock,
        .lock_key = app->config.lock_key, .wall = app->config.wall, .random = app->config.random,
        .outlet = {.context = app, .deliver = desk_app_outlet}, .guard = &app->guard,
        .tables = {.kinds = app->memory->kinds, .kind_cap = DESK_APP_PLAN_KINDS, .refs = app->memory->refs,
                   .ref_cap = DESK_APP_PLAN_REFS, .instances = app->memory->instances, .instance_cap = DESK_APP_PLAN_INSTANCES},
        .memory = {.bytes = app->memory->host_bytes, .size = sizeof app->memory->host_bytes},
        .scratch = app->memory->scratch, .scratch_bytes = sizeof app->memory->scratch,
        .group_bytes = DESK_APP_GROUP_BYTES, .window_bytes = DESK_APP_WINDOW_BYTES,
        .block_bytes = DESK_APP_BLOCK_BYTES, .group_steps = DRVLOOP_RUN_STEPS, .refusal_limit = DESK_APP_REFUSAL_LIMIT,
        .reserve_bytes = (uint64_t)DESK_INBOX_INPUTS * (uint64_t)DESK_STEP_BYTES, .check_states = app->config.check_states,
    };
    return evhost_open(&app->host, &host_cfg, &app->open_report);
}

static void desk_app_seed_state(desk_app *app, desk_app_memory *memory, const desk_app_config *config) {
    app->memory = memory;
    app->config = *config;
    app->last_probe_status = GUEST_CONSOLE_PROBE_UNKNOWN;
    app->next_mon_req_num = 1u;
    app->next_probe_num = 1u;
    desk_app_copy_secret_names(app, config);
}

static desk_app_rc desk_app_open_and_clear(desk_app *app) {
    if (desk_app_open_host(app) != EVHOST_OK) {
        secrets_forget(&app->secret_store);
        return DESK_APP_E_HOST;
    }
    desk_app_mark_framecheck_kinds(app);
    desk_media_end(app);
    if (app->media_left != 0u) {
        evhost_close(&app->host);
        secrets_forget(&app->secret_store);
        return DESK_APP_E_DRIVER;
    }
    return DESK_APP_OK;
}

static void desk_app_assume_space_held(desk_app *app) {
    const input_state *input = desk_app_input_state(app);
    if (input == NULL) return;
    if (input->cut_at_start != INPUT_ACTIVE_TYPE && input->cut_at_start != INPUT_ACTIVE_BLOB_TYPE) return;
    desk_app_keys_set(&app->mon_keys_down, GUESTMON_KEY_SPACE, true);
}

desk_app_rc desk_app_start(desk_app *app, desk_app_memory *memory, const desk_app_config *config) {
    desk_app_rc opened;
    if (app == NULL || memory == NULL) return DESK_APP_E_ARG;
    memset(app, 0, sizeof *app);
    if (!desk_app_config_ok(config)) return DESK_APP_E_CONFIG;
    desk_app_seed_state(app, memory, config);
    if (!desk_app_load_secrets(app)) return DESK_APP_E_SECRETS;
    if (!desk_app_init_drivers(app)) {
        secrets_forget(&app->secret_store);
        return DESK_APP_E_DRIVER;
    }
    opened = desk_app_open_and_clear(app);
    if (opened != DESK_APP_OK) return opened;
    desk_app_lookup_selectors(app);
    app->open = 1u;
    app->mon_start_release = 1u;
    desk_app_assume_space_held(app);
    return DESK_APP_OK;
}

void desk_app_stop(desk_app *app) {
    if (app == NULL) return;
    if (app->open != 0u) {
        desk_media_end(app);
        evhost_close(&app->host);
        app->open = 0u;
    }
    (void)app->config.qmp.ops->close(app->config.qmp.context);
    secrets_forget(&app->secret_store);
    memset(app->creds_why, 0, sizeof app->creds_why);
}

static desk_app_rc desk_app_map_loop_rc(drvloop_rc loop_rc) {
    if (loop_rc == DRVLOOP_LOW_SPACE) return DESK_APP_E_LOW_SPACE;
    if (loop_rc == DRVLOOP_OK) return DESK_APP_OK;
    return DESK_APP_E_HOST;
}

static uint32_t desk_app_away_ms(const desk_app *app) {
    uint64_t now_ms = app->config.mono.ops->now_ms(app->config.mono.ctx);
    if (app->clock_started == 0u || now_ms <= app->tick_last_ms) return 0u;
    return core_at_most_u32(now_ms - app->tick_last_ms, UINT32_MAX);
}

desk_app_rc desk_app_turn(desk_app *app) {
    uint32_t away_ms;
    drvloop_rc loop_rc;
    if (app == NULL || app->open == 0u || !evhost_is_open(&app->host)) return DESK_APP_E_CLOSED;
    away_ms = desk_app_away_ms(app);
    desk_app_step_clock(app);
    desk_app_flush_queues(app);
    loop_rc = drvloop_turn(&app->loop);
    if (loop_rc != DRVLOOP_OK && loop_rc != DRVLOOP_LOW_SPACE) return DESK_APP_E_HOST;
    desk_app_flush_queues(app);
    desk_app_step_drivers(app, away_ms, loop_rc == DRVLOOP_LOW_SPACE);
    desk_app_flush_queues(app);
    loop_rc = drvloop_turn(&app->loop);
    return app->report_lost != 0u ? DESK_APP_E_HOST : desk_app_map_loop_rc(loop_rc);
}

static void desk_app_note_verify_asked(desk_app *app, const unsigned char *payload) {
    work_verify_asked asked;
    memcpy(&asked, payload, sizeof asked);
    memset(&app->verify_wait, 0, sizeof app->verify_wait);
    app->verify_wait.active = 1u;
    app->verify_wait.question_kind = asked.question_code == WORK_QID_READBACK_OUTCOME
                                         ? WORK_QKIND_READBACK
                                         : WORK_QKIND_STEP;
    app->verify_wait.question_code = asked.question_code;
    app->verify_wait.step_index = asked.step_index;
    app->verify_wait.run_id = asked.run_id;
    memcpy(app->verify_wait.frame_hash, asked.frame_hash, WORK_HASH_BYTES);
}

static void desk_app_note_preview_asked(desk_app *app, const unsigned char *payload) {
    work_preview_asked asked;
    memcpy(&asked, payload, sizeof asked);
    memset(&app->preview_wait, 0, sizeof app->preview_wait);
    app->preview_wait.active = 1u;
    app->preview_wait.question_kind = WORK_QKIND_PREVIEW;
    app->preview_wait.question_code = asked.question_code;
    app->preview_wait.step_index = asked.step_index;
    app->preview_wait.run_id = asked.run_id;
    app->preview_wait.field_code = asked.field_code;
    memcpy(app->preview_wait.frame_hash, asked.frame_hash, WORK_HASH_BYTES);
    memcpy(app->preview_wait.field_hash, asked.field_hash, WORK_HASH_BYTES);
}

void desk_app_note_verifier(desk_app *app, uint16_t kind, const unsigned char *payload, uint32_t len) {
    if (kind == WORK_VERIFY_ASKED && len == sizeof(work_verify_asked)) {
        desk_app_note_verify_asked(app, payload);
    } else if (kind == WORK_PREVIEW_ASKED && len == sizeof(work_preview_asked)) {
        desk_app_note_preview_asked(app, payload);
    } else if (kind == GUEST_CONSOLE_LANDMARK_WANTED && len == sizeof(guest_console_landmark_wanted)) {
        memcpy(&app->landmark_wait.wanted, payload, sizeof app->landmark_wait.wanted);
        app->landmark_wait.active = 1u;
    }
}

static void desk_app_clear_reply(desk_app *app, const void *payload, uint32_t len) {
    work_verify_replied reply;
    if (payload == NULL || len != sizeof reply) return;
    memcpy(&reply, payload, sizeof reply);
    if (reply.question_kind == WORK_QKIND_PREVIEW) app->preview_wait.active = 0u;
    else app->verify_wait.active = 0u;
}

static void desk_app_clear_landmark(desk_app *app, const void *payload, uint32_t len) {
    guest_console_landmark_checked checked;
    if (payload == NULL || len != sizeof checked) return;
    memcpy(&checked, payload, sizeof checked);
    if (checked.check_id == app->landmark_wait.wanted.check_id &&
        checked.site_id == app->landmark_wait.wanted.site_id) {
        app->landmark_wait.active = 0u;
    }
}

void desk_app_clear_verifier(desk_app *app, uint16_t kind, const void *payload, uint32_t len) {
    if (kind == WORK_PREVIEW_ENDED) app->preview_wait.active = 0u;
    else if (kind == WORK_READBACK_ENDED || kind == WORK_RUN_ENDED) {
        app->verify_wait.active = 0u;
        app->preview_wait.active = 0u;
    } else if (kind == WORK_VERIFY_REPLIED) desk_app_clear_reply(app, payload, len);
    else if (kind == GUEST_CONSOLE_LANDMARK_CHECKED) desk_app_clear_landmark(app, payload, len);
}

desk_app_rc desk_app_push_input(desk_app *app, uint16_t kind, const void *payload, uint32_t len) {
    evhost_input input = {.system = DESK_APP_SYSTEM, .kind = kind, .len = len, .payload = payload};
    evhost_rc pushed;
    if (app == NULL || app->open == 0u) return DESK_APP_E_CLOSED;
    if (!desk_app_is_external_input(kind)) {
        if (app->counts.forbidden_inputs < UINT64_MAX) app->counts.forbidden_inputs++;
        return DESK_APP_E_FORBIDDEN;
    }
    pushed = evhost_push(&app->host, &input);
    if (pushed == EVHOST_FULL) return DESK_APP_E_FULL;
    if (pushed != EVHOST_OK) return DESK_APP_E_ARG;
    desk_app_clear_verifier(app, kind, payload, len);
    return DESK_APP_OK;
}

void desk_app_set_observer(desk_app *app, const desk_app_observer_ops *observer, void *context) {
    if (app == NULL || (observer != NULL && observer->observe == NULL)) return;
    app->observer = observer;
    app->observer_context = context;
}

size_t desk_app_secret_names(const desk_app *app, core_str_t *out_names, size_t capacity) {
    if (app == NULL || out_names == NULL || capacity < DESK_APP_SECRET_NAMES) return 0u;
    out_names[0] = (core_str_t){app->club_secret, app->club_secret_len};
    out_names[1] = (core_str_t){app->verifier_secret, app->verifier_secret_len};
    return DESK_APP_SECRET_NAMES;
}

bool desk_app_pending_verify(const desk_app *app, desk_app_verifier_wait *out_wait) {
    if (app == NULL || out_wait == NULL || app->verify_wait.active == 0u) return false;
    *out_wait = app->verify_wait;
    return true;
}

bool desk_app_pending_preview(const desk_app *app, desk_app_verifier_wait *out_wait) {
    if (app == NULL || out_wait == NULL || app->preview_wait.active == 0u) return false;
    *out_wait = app->preview_wait;
    return true;
}

bool desk_app_pending_landmark(const desk_app *app, guest_console_landmark_wanted *out_wanted) {
    if (app == NULL || out_wanted == NULL || app->landmark_wait.active == 0u) return false;
    *out_wanted = app->landmark_wait.wanted;
    return true;
}

const desk_app_counts *desk_app_get_counts(const desk_app *app) {
    return app == NULL ? NULL : &app->counts;
}

const void *desk_app_selector_state(const desk_app *app, uint16_t selector, uint32_t *out_bytes) {
    if (app == NULL || app->open == 0u || selector == EVHOST_NONE) return NULL;
    return evhost_state(&app->host, DESK_APP_SYSTEM, selector, out_bytes);
}

evreplay_rc desk_app_replay(ports_kfs_t data_files, core_str_t file_name, desk_app_replay_mem *replay_mem,
                            evreplay_report *report) {
    evreplay_config cfg;
    if (replay_mem == NULL) return EVREPLAY_ARG;
    if (!desk_system_bind(&replay_mem->sys_binding, DESK_APP_SYSTEM + 1u)) return EVREPLAY_ARG;
    replay_mem->bound_systems[0] = &replay_mem->sys_binding.system;
    replay_mem->bound_app = (ev_application){.name = "desk", .systems = replay_mem->bound_systems, .system_count = 1u};
    cfg = (evreplay_config){
        .application = &replay_mem->bound_app, .files = data_files, .file_name = file_name,
        .guard = &replay_mem->guard,
        .tables = {.kinds = replay_mem->kinds, .kind_cap = DESK_APP_PLAN_KINDS, .refs = replay_mem->refs,
                   .ref_cap = DESK_APP_PLAN_REFS, .instances = replay_mem->instances, .instance_cap = DESK_APP_PLAN_INSTANCES},
        .memory = replay_mem->bytes, .memory_bytes = sizeof replay_mem->bytes,
        .scratch = replay_mem->scratch, .scratch_bytes = sizeof replay_mem->scratch,
        .group_bytes = DESK_APP_GROUP_BYTES, .window_bytes = DESK_APP_WINDOW_BYTES, .fold_only = true,
    };
    replay_mem->guard.poisoned = false;
    return evreplay_run(&replay_mem->engine, &cfg, report);
}
