#include <string.h>

#include "apps/desk/root/desk_test_site.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "tools/e2e/desk/desk_local_control_locate.h"
#include "tools/e2e/desk/desk_local_control_none.h"
#include "tools/e2e/desk/desk_local_site.h"
#include "lib/fmt/sha256/sha256.h"
#include "tools/e2e/desk/src/scene_internal.h"

static const char desk_scene_reviewed_hash[] =
    "14981046a67859eb67af3731a6e8ed3b93f5738fd2fd8c573e59825afccb2b45";

static const char desk_scene_field_object[] =
    "{\"title\":\"\xD0\xA8\xD0\xBE\xD1\x83 1\",\"body_text\":\"\xD0\x92\xD1\x80\xD0\xB0\xD1\x82\xD0\xB8 20:00\",\"event_date\":\"2027-03-14\"}";

static const char desk_scene_creds[] =
    "DESK_CLUB_TOKEN=fake-club-secret-token-99\n"
    "DESK_CLUB_TOKEN_HOSTS=club.test.example\n"
    "DESK_VERIFIER_KEY=fake-verifier-secret-key-77\n";

void desk_scene_set_stat(desk_scene *scene, const char *path, desk_ctl_stat_rc result) {
    desk_scene_stat_entry *slot = NULL;
    for (uint32_t idx = 0u; idx < DESK_SCENE_STAT_MAX; idx++) {
        if (scene->stat_rows[idx].used != 0u && strcmp(scene->stat_rows[idx].path, path) == 0) {
            slot = &scene->stat_rows[idx];
            break;
        }
        if (slot == NULL && scene->stat_rows[idx].used == 0u) slot = &scene->stat_rows[idx];
    }
    if (slot == NULL) return;
    memset(slot, 0, sizeof *slot);
    slot->used = 1u;
    slot->result = result;
    slot->info.owner_uid = DESK_SCENE_LOCK_UID;
    slot->info.mode = 0600u;
    memcpy(slot->path, path, strlen(path));
}

bool desk_scene_put_file(simfs_t *sim, const char *name, core_str_t bytes, uint16_t mode) {
    ports_kfs_t port = simfs_port(sim);
    return port.ops->replace(port.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes.ptr, bytes.len}, mode) == PORTS_KFS_OK;
}

static simfs_t *desk_scene_place_fs(desk_scene *scene, uint8_t place) {
    if (place == DESK_ROOT_PLACE_DATA) return &scene->data_fs;
    if (place == DESK_ROOT_PLACE_BLOBS) return &scene->blob_fs;
    if (place == DESK_ROOT_PLACE_SHOTS) return &scene->shots_fs;
    if (place == DESK_ROOT_PLACE_CREDS) return &scene->creds_fs;
    if (place == DESK_ROOT_PLACE_SETTINGS) return &scene->settings_fs;
    if (place == DESK_ROOT_PLACE_STATUS) return &scene->status_fs;
    if (place == DESK_ROOT_PLACE_SPOOL) return &scene->spool_fs;
    if (place == DESK_ROOT_PLACE_MEDIA) return &scene->media_fs;
    return NULL;
}

static bool desk_scene_open_place(void *context, uint8_t place, core_str_t path, ports_kfs_t *out_files) {
    desk_scene *scene = context;
    simfs_t *sim;
    (void)path;
    sim = desk_scene_place_fs(scene, place);
    if (sim == NULL) return false;
    *out_files = simfs_port(sim);
    return true;
}

static void desk_scene_close_places(void *context) {
    (void)context;
}

static void desk_scene_say(void *context, bool error, core_str_t line) {
    (void)context;
    (void)error;
    (void)line;
}

static bool desk_scene_stopping(void *context) {
    (void)context;
    return true;
}

static ports_lock_err_t desk_scene_lock_acquire(void *context, core_str_t key, uint64_t deadline_ms) {
    desk_scene *scene = context;
    (void)key;
    (void)deadline_ms;
    if (scene->host_lock_held != 0u) return PORTS_LOCK_E_BUSY;
    scene->host_lock_held = 1u;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t desk_scene_lock_release(void *context) {
    desk_scene *scene = context;
    scene->host_lock_held = 0u;
    return PORTS_LOCK_OK;
}

static bool desk_scene_lock_held(void *context) {
    desk_scene *scene = context;
    return scene->host_lock_held != 0u;
}

static const ports_lock_ops_t desk_scene_lock_ops = {
    .acquire = desk_scene_lock_acquire,
    .release = desk_scene_lock_release,
    .held = desk_scene_lock_held,
};

static consolelock_stat_rc desk_scene_stat_probe(void *context, const char *path, uint32_t *out_uid) {
    desk_scene *scene = context;
    (void)path;
    if (scene->lock_file_present == 0u) return CONSOLELOCK_STAT_MISSING;
    *out_uid = DESK_SCENE_LOCK_UID;
    return CONSOLELOCK_STAT_REGULAR;
}

static const consolelock_stat_ops desk_scene_stat_ops = {.probe = desk_scene_stat_probe};

static desk_ctl_stat_rc desk_scene_ctl_stat_probe(void *context, const char *path, desk_ctl_stat_info *out_info) {
    desk_scene *scene = context;
    if (path == NULL || out_info == NULL) return DESK_CTL_STAT_IO;
    memset(out_info, 0, sizeof *out_info);
    for (uint32_t idx = 0u; idx < DESK_SCENE_STAT_MAX; idx++) {
        if (scene->stat_rows[idx].used != 0u && strcmp(scene->stat_rows[idx].path, path) == 0) {
            *out_info = scene->stat_rows[idx].info;
            return scene->stat_rows[idx].result;
        }
    }
    return DESK_CTL_STAT_MISSING;
}

static const desk_ctl_stat_ops desk_scene_ctl_stat_ops = {.probe = desk_scene_ctl_stat_probe};

static void desk_scene_playbook_source(uint32_t case_id, const void **out_source, size_t *out_length) {
    if (!desk_scene_local_case(case_id)) {
        *out_source = desk_root_test_site_playbook;
        *out_length = desk_root_test_site_playbook_len;
        return;
    }
    if (desk_scene_control_case(case_id) && case_id != DESK_SCENE_CASE_LOCAL_CONTROL_CROP_NONE) {
        *out_source = desk_local_control_locate_playbook;
        *out_length = desk_local_control_locate_playbook_len;
        return;
    }
    if (desk_scene_control_case(case_id)) {
        *out_source = desk_local_control_none_playbook;
        *out_length = desk_local_control_none_playbook_len;
        return;
    }
    *out_source = desk_local_site_playbook;
    *out_length = desk_local_site_playbook_len;
}

static void desk_scene_copy_playbook(desk_scene *scene, uint32_t case_id) {
    const void *source = NULL;
    size_t length = 0u;
    desk_scene_playbook_source(case_id, &source, &length);
    if (length == 0u || length > PLAYBOOK_FILE_MAX) return;
    memcpy(scene->playbook_text, source, length);
    scene->playbook_text[length] = '\0';
    if (!sha256_of(scene->playbook_text, length, scene->playbook_hash)) return;
    desk_scene_hex_lower(scene->playbook_hash, 32u, scene->playbook_hash_hex);
    scene->playbook_hash_hex[64] = '\0';
}

static bool desk_scene_hash_value(const char *text, uint8_t *out_hash) {
    return sha256_of(text, strlen(text), out_hash);
}

static bool desk_scene_hash_value(const char *text, uint8_t *out_hash);

static bool desk_scene_add_preview_field(desk_scene *scene, uint16_t slot, uint8_t field_code,
                                         const char *value) {
    if (!desk_scene_hash_value(value, scene->preview_fields[slot].field_hash)) return false;
    scene->preview_fields[slot].field_code = field_code;
    return true;
}

static bool desk_scene_setup_fields(desk_scene *scene) {
    size_t length = strlen(desk_scene_field_object);
    uint8_t object_hash[WORK_HASH_BYTES];
    if (length >= sizeof scene->field_object) return false;
    memcpy(scene->field_object, desk_scene_field_object, length + 1u);
    scene->field_object_len = desk_scene_u32_of(length);
    if (!sha256_of(desk_scene_field_object, length, object_hash)) return false;
    desk_scene_hex_lower(object_hash, 32u, scene->field_hash_hex);
    scene->field_hash_hex[64] = '\0';
    if (!desk_scene_add_preview_field(scene, 0u, WORK_FIELD_TITLE, "\xD0\xA8\xD0\xBE\xD1\x83 1")) return false;
    if (!desk_scene_add_preview_field(scene, 1u, WORK_FIELD_EVENT_DATE, "2027-03-14")) return false;
    if (!desk_scene_add_preview_field(scene, 2u, WORK_FIELD_BODY_TEXT, "\xD0\x92\xD1\x80\xD0\xB0\xD1\x82\xD0\xB8 20:00")) return false;
    scene->preview_field_count = 3u;
    return true;
}

static bool desk_scene_parse_steps(desk_scene *scene) {
    playbook_error_t error = {0};
    if (playbook_parse(core_str_from_cstr(scene->playbook_text), &scene->parsed_book, &error) != PLAYBOOK_OK) {
        return false;
    }
    if (scene->parsed_book.step_count == 0u || scene->parsed_book.step_count > WORK_STEPS_MAX) return false;
    for (uint16_t idx = 0u; idx < scene->parsed_book.step_count; idx++) {
        const playbook_step_t *step = &scene->parsed_book.steps[idx];
        const playbook_screen_t *screen = &scene->parsed_book.screens[step->screen_index];
        uint8_t screen_id = desk_scene_screen_from_name(core_str_from_cstr(screen->name));
        if (screen_id == DESK_SCENE_SCREEN_NONE) return false;
        scene->step_screens[idx] = screen_id;
    }
    scene->step_count = scene->parsed_book.step_count;
    return true;
}

static void desk_scene_configure_defaults(desk_scene *scene) {
    scene->job_flags = 0u;
    scene->strict_step_question = 0u;
    scene->override_step = DESK_SCENE_NO_STEP;
    scene->override_screen = DESK_SCENE_SCREEN_NONE;
    scene->readback_screen = DESK_SCENE_SCREEN_POST_PUBLISHED;
    scene->preview_refused = 0u;
    scene->landmark_answer = WORK_VERIFY_YES;
    scene->landmark_screen = DESK_SCENE_SCREEN_SIGNED_IN_HOME;
    scene->claim_limit = 1u;
    scene->locate_frame = DESK_SCENE_SCREEN_NONE;
    scene->locate_answer = WORK_VERIFY_NO;
    scene->locate_point_x = 0u;
    scene->locate_point_y = 0u;
}

static void desk_scene_configure_special(desk_scene *scene, uint32_t case_id) {
    if (case_id == DESK_SCENE_CASE_UNEXPECTED_SCREEN) {
        scene->override_step = 5u;
        scene->override_screen = DESK_SCENE_SCREEN_UNEXPECTED_POPUP;
    } else if (case_id == DESK_SCENE_CASE_LANDMARK_FAILED) {
        scene->override_step = 0u;
        scene->override_screen = DESK_SCENE_SCREEN_SIGN_IN_PAGE;
    } else if (case_id == DESK_SCENE_CASE_KILL_AFTER_SUBMIT) {
        scene->readback_screen = DESK_SCENE_SCREEN_UNEXPECTED_POPUP;
    } else if (case_id == DESK_SCENE_CASE_PREPARE_ONLY) {
        scene->job_flags = WORK_RUN_FLAG_PREPARE_ONLY;
    } else if (case_id == DESK_SCENE_CASE_NO_DEFAULT_QUESTION) {
        scene->strict_step_question = 1u;
    } else if (case_id == DESK_SCENE_CASE_VERIFIER_REFUSED) {
        scene->preview_refused = 1u;
    } else if (case_id == DESK_SCENE_CASE_CONSOLE_THEN_LANDMARK) {
        scene->claim_limit = 2u;
    }
}

static void desk_scene_configure_control(desk_scene *scene, uint32_t case_id) {
    if (!desk_scene_control_case(case_id)) return;
    if (case_id == DESK_SCENE_CASE_LOCAL_CONTROL_CROP_MATCH) return;
    scene->locate_frame = DESK_SCENE_SCREEN_TITLE_FOCUSED;
    if (case_id != DESK_SCENE_CASE_LOCAL_CONTROL_CROP_LOCATE) return;
    scene->locate_answer = WORK_VERIFY_POINT;
    scene->locate_point_x = 321u;
    scene->locate_point_y = 456u;
}

static void desk_scene_configure_case(desk_scene *scene, uint32_t case_id) {
    desk_scene_configure_defaults(scene);
    desk_scene_configure_special(scene, case_id);
    desk_scene_configure_control(scene, case_id);
}

static bool desk_scene_write_settings(desk_scene *scene, uint32_t seed) {
    core_buf_t out;
    if (!core_buf_init(&out, scene->settings_text, sizeof scene->settings_text)) return false;
    core_buf_put_str(&out, core_str_from_cstr("site 1 site_test\nplaybook "));
    core_buf_put_str(&out, core_str_from_cstr(scene->local_fixture != 0u ? "desk_local_site.pb "
                                                                         : "desk_test_site.pb "));
    core_buf_put_str(&out, core_str_from_cstr(scene->playbook_hash_hex));
    core_buf_put_str(&out, core_str_from_cstr("\nsite_rest 86400 0 0\n"
                                              "club_config club.test.example /mcp DESK_CLUB_TOKEN 0 5 300 10000\n"
                                              "console_settings 10 0\nconsole_landmark 1 "));
    core_buf_put_str(&out, core_str_from_cstr(scene->playbook_hash_hex));
    core_buf_put_str(&out, core_str_from_cstr(" 1\ninput_caps 64 5 2\ninput_frame 1280 800\ninput_seed "));
    core_buf_put_u64(&out, (uint64_t)seed);
    core_buf_put_str(&out, core_str_from_cstr("\nscreen_size 1280 800\nverify_timeout 3\n"));
    if (core_buf_overflow(&out)) return false;
    return desk_scene_put_file(&scene->settings_fs, "desk.cfg", core_buf_str(&out), 0600u);
}

static bool desk_scene_write_files(desk_scene *scene, uint32_t seed) {
    const char *book_file = scene->local_fixture != 0u ? "desk_local_site.pb" : "desk_test_site.pb";
    const char *book_path = scene->local_fixture != 0u ? "/etc/desk/desk_local_site.pb"
                                                        : "/etc/desk/desk_test_site.pb";
    if (!desk_scene_put_file(&scene->creds_fs, "desk.creds",
                             (core_str_t){desk_scene_creds, strlen(desk_scene_creds)}, 0400u)) return false;
    if (!desk_scene_put_file(&scene->settings_fs, book_file,
                             (core_str_t){scene->playbook_text, strlen(scene->playbook_text)}, 0600u)) return false;
    if (!desk_scene_write_settings(scene, seed)) return false;
    desk_scene_set_stat(scene, "/etc/desk/desk.cfg", DESK_CTL_STAT_REGULAR);
    desk_scene_set_stat(scene, book_path, DESK_CTL_STAT_REGULAR);
    return true;
}

static void desk_scene_init_paths(desk_scene *scene) {
    scene->settings.data_dir = core_str_from_cstr("data");
    scene->settings.blobs_dir = core_str_from_cstr("blobs");
    scene->settings.shots_dir = core_str_from_cstr("/var/shots");
    scene->settings.media_dir = core_str_from_cstr("media");
    scene->settings.creds_dir = core_str_from_cstr("creds");
    scene->settings.creds_file = core_str_from_cstr("desk.creds");
    scene->settings.socket_path = core_str_from_cstr("qmp.sock");
    scene->settings.lock_path = core_str_from_cstr("console.lock");
    scene->settings.settings_full = core_str_from_cstr("/etc/desk/desk.cfg");
    scene->settings.settings_dir = core_str_from_cstr("/etc/desk");
    scene->settings.settings_file = core_str_from_cstr("desk.cfg");
}

static void desk_scene_init_settings(desk_scene *scene) {
    desk_root_defaults(&scene->settings);
    desk_scene_init_paths(scene);
    scene->settings.lock_uid = DESK_SCENE_LOCK_UID;
    scene->settings.club_host = core_str_from_cstr("club.test.example");
    scene->settings.verifier_timeout_s = 3u;
    scene->settings.status_dir = core_str_from_cstr("/run/desk");
    scene->settings.status_file = core_str_from_cstr("desk.status");
    scene->settings.owner_uid = DESK_SCENE_LOCK_UID;
    scene->settings.has_owner_uid = 1u;
}

static const desk_root_world_ops desk_scene_world_ops = {
    .open_place = desk_scene_open_place,
    .close_places = desk_scene_close_places,
    .say = desk_scene_say,
    .stopping = desk_scene_stopping,
};

static const https_transport_ops desk_scene_transport_ops = {.exchange = desk_scene_exchange};

static void desk_scene_bind_world(desk_scene *scene) {
    scene->world = (desk_root_world){
        .context = scene,
        .ops = &desk_scene_world_ops,
        .shots_reader = simforeign_port(&scene->shots_folder),
        .lock = {.ops = &desk_scene_lock_ops, .ctx = scene},
        .lock_key = core_str_from_cstr("events.raw.lock"),
        .mono = simclock_port(&scene->clock),
        .wall = simclock_wall_port(&scene->clock),
        .random = simrng_port(&scene->rng),
        .qmp = {.ops = &desk_scene_qmp_ops, .context = scene},
        .console_stat = {.ops = &desk_scene_stat_ops, .context = scene},
        .ctl_stat = {.ops = &desk_scene_ctl_stat_ops, .context = scene},
        .transport = {.context = scene, .ops = &desk_scene_transport_ops},
        .sink = {.context = scene, .say = desk_scene_say},
    };
}

static void desk_scene_init_simfs(desk_scene *scene) {
    (void)simfs_init(&scene->data_fs, (simfs_storage){scene->data_mem, sizeof scene->data_mem}, 16u, DESK_SCENE_DATA_BYTES);
    (void)simfs_init(&scene->blob_fs, (simfs_storage){scene->blob_mem, sizeof scene->blob_mem}, 64u, DESK_SCENE_BLOB_BYTES);
    (void)simfs_init(&scene->shots_fs, (simfs_storage){scene->shots_mem, sizeof scene->shots_mem}, 16u, DESK_SCENE_SHOTS_BYTES);
    scene->shots_folder = (simforeign){.files = simfs_port(&scene->shots_fs)};
    (void)simfs_init(&scene->creds_fs, (simfs_storage){scene->creds_mem, sizeof scene->creds_mem}, 4u, DESK_SCENE_CREDS_BYTES);
    (void)simfs_init(&scene->settings_fs, (simfs_storage){scene->settings_mem, sizeof scene->settings_mem}, 8u, DESK_SCENE_SETTINGS_BYTES);
    (void)simfs_init(&scene->status_fs, (simfs_storage){scene->status_mem, sizeof scene->status_mem}, 4u, DESK_SCENE_STATUS_BYTES);
    (void)simfs_init(&scene->spool_fs, (simfs_storage){scene->spool_mem, sizeof scene->spool_mem}, 16u, DESK_SCENE_SPOOL_BYTES);
    (void)simfs_init(&scene->media_fs, (simfs_storage){scene->media_mem, sizeof scene->media_mem}, 16u, DESK_SCENE_MEDIA_BYTES);
}

static bool desk_scene_prepare_scene(desk_scene *scene, uint32_t seed, uint32_t case_id) {
    scene->local_fixture = desk_scene_local_case(case_id) ? 1u : 0u;
    desk_scene_copy_playbook(scene, case_id);
    if (scene->local_fixture == 0u && strcmp(scene->playbook_hash_hex, desk_scene_reviewed_hash) != 0) {
        return false;
    }
    if (!desk_scene_setup_fields(scene)) return false;
    if (!desk_scene_init_screens(scene, case_id)) return false;
    if (!desk_scene_parse_steps(scene)) return false;
    desk_scene_configure_case(scene, case_id);
    if (!desk_scene_write_files(scene, seed)) return false;
    return desk_scene_place_local_crop(scene, case_id);
}

bool desk_scene_open_scene(desk_scene *scene, uint32_t seed, uint32_t case_id) {
    qmpsim_config qcfg;
    memset(scene, 0, sizeof *scene);
    desk_scene_init_simfs(scene);
    simclock_init(&scene->clock, 5000u);
    simclock_wall_set(&scene->clock, 1800000000, 0u);
    simrng_seed(&scene->rng, 42u);
    memset(&qcfg, 0, sizeof qcfg);
    qcfg.record_buf = scene->qmp_record;
    qcfg.record_cap = sizeof scene->qmp_record;
    (void)qmpsim_init(&scene->qmp, &qcfg);
    desk_scene_init_settings(scene);
    if (!desk_scene_prepare_scene(scene, seed, case_id)) return false;
    desk_scene_bind_world(scene);
    scene->lock_file_present = 1u;
    return desk_scene_start_app(scene);
}

bool desk_scene_start_app(desk_scene *scene) {
    if (desk_root_open_app(&scene->world, &scene->app, &scene->memory, &scene->settings) != DESK_APP_OK) return false;
    if (desk_root_open_ctl(&scene->world, &scene->app, &scene->ctl, &scene->settings) != DESK_APP_OK) return false;
    return true;
}

bool desk_scene_stop_app(desk_scene *scene) {
    desk_app_stop(&scene->app);
    scene->host_lock_held = 0u;
    return true;
}

bool desk_scene_restart_app(desk_scene *scene) {
    if (!desk_scene_stop_app(scene)) return false;
    memset(&scene->app, 0, sizeof scene->app);
    scene->restarted = 1u;
    return desk_scene_start_app(scene);
}

static bool desk_scene_settle_config(desk_scene *scene) {
    for (uint32_t turn = 0u; turn < DESK_SCENE_SETTLE_TURNS; turn++) {
        if (!desk_scene_turn(scene, DESK_SCENE_STEP_MS)) return false;
        if (scene->ctl.settings_loaded != 0u && scene->ctl.settings_dirty_apply == 0u) break;
    }
    if (scene->ctl.settings_errors != 0u) return false;
    return scene->ctl.settings_loaded != 0u;
}

static bool desk_scene_settle_playbook(desk_scene *scene) {
    const run_state *run;
    for (uint32_t extra = 0u; extra < 4u; extra++) {
        if (!desk_scene_turn(scene, DESK_SCENE_STEP_MS)) return false;
    }
    run = desk_scene_selector(scene, scene->app.sel_run, NULL);
    return run != NULL && run->has_playbook != 0u;
}

bool desk_scene_settle_initial(desk_scene *scene) {
    if (!desk_scene_settle_config(scene)) return false;
    if (!desk_scene_settle_playbook(scene)) return false;
    scene->lock_file_present = 0u;
    return true;
}

const void *desk_scene_selector(const desk_scene *scene, uint16_t selector, uint32_t *out_bytes) {
    return desk_app_selector_state(&scene->app, selector, out_bytes);
}

bool desk_scene_now_us(const desk_scene *scene, int64_t *out_us) {
    ports_wall_time_t now = {0};
    if (scene->world.wall.ops == NULL || scene->world.wall.ops->now_utc == NULL) return false;
    if (scene->world.wall.ops->now_utc(scene->world.wall.ctx, &now) != PORTS_WALL_OK) return false;
    if (now.sec < 0 || now.sec > INT64_MAX / 1000000) return false;
    *out_us = now.sec * 1000000 + (int64_t)now.ms * 1000;
    return true;
}
