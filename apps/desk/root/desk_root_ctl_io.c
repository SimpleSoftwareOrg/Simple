#include <string.h>

#include "apps/desk/root/desk_root.h"

static void desk_root_copy_zstr(char *dst, size_t cap, core_str_t src) {
    size_t copy_len = src.len >= cap ? cap - 1u : src.len;
    memset(dst, 0, cap);
    if (src.ptr != NULL && copy_len > 0u) memcpy(dst, src.ptr, copy_len);
}

static void desk_root_say_line(desk_root_world *world, bool error, const char *text) {
    world->say(world->context, error, core_str_from_cstr(text));
}

static void desk_root_ctl_bind_settings(desk_root_world *world, desk_ctl_state *ctl,
                                        const desk_root_settings *settings) {
    if (settings->settings_full.len == 0u) return;
    if (world->open_place(world->context, DESK_ROOT_PLACE_SETTINGS,
                          settings->settings_dir, &ctl->settings_files)) {
        ctl->has_settings = 1u;
        desk_root_copy_zstr(ctl->settings_full_path, sizeof ctl->settings_full_path, settings->settings_full);
        desk_root_copy_zstr(ctl->settings_dir_path, sizeof ctl->settings_dir_path, settings->settings_dir);
        desk_root_copy_zstr(ctl->settings_file_name, sizeof ctl->settings_file_name, settings->settings_file);
    }
}

static void desk_root_ctl_bind_spool(desk_root_world *world, desk_ctl_state *ctl,
                                     const desk_root_settings *settings) {
    if (settings->spool_dir.len > 0u &&
        world->open_place(world->context, DESK_ROOT_PLACE_SPOOL,
                          settings->spool_dir, &ctl->spool_files)) {
        ctl->has_spool = 1u;
        desk_root_copy_zstr(ctl->spool_dir_path, sizeof ctl->spool_dir_path, settings->spool_dir);
    }
}

static void desk_root_ctl_bind_status_spool(desk_root_world *world, desk_app *app,
                                            desk_ctl_state *ctl, const desk_root_settings *settings) {
    if (settings->status_file.len > 0u &&
        world->open_place(world->context, DESK_ROOT_PLACE_STATUS,
                          settings->status_dir, &ctl->status_files)) {
        ctl->has_status = 1u;
        desk_root_copy_zstr(ctl->status_file_name, sizeof ctl->status_file_name, settings->status_file);
    } else if (settings->status_file.len == 0u) {
        ctl->status_files = app->config.data_files;
        ctl->has_status = 1u;
        desk_root_copy_zstr(ctl->status_file_name, sizeof ctl->status_file_name,
                            core_str_from_cstr("desk.status"));
    }
    desk_root_ctl_bind_spool(world, ctl, settings);
}

desk_app_rc desk_root_open_ctl(desk_root_world *world, desk_app *app, desk_ctl_state *ctl,
                               const desk_root_settings *settings) {
    if (world == NULL || app == NULL || ctl == NULL || settings == NULL) return DESK_APP_E_ARG;
    memset(ctl, 0, sizeof *ctl);
    ctl->stat_port = world->ctl_stat;
    ctl->mono = world->mono;
    ctl->wall = world->wall;
    ctl->has_reader = app->memory->pages.ready ? 1u : 0u;
    ctl->owner_uid = settings->has_owner_uid != 0u ? settings->owner_uid : settings->lock_uid;
    ctl->verifier_secret_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(settings->verifier_secret_name.len));
    desk_root_copy_zstr(ctl->verifier_secret_name, sizeof ctl->verifier_secret_name,
                        settings->verifier_secret_name);
    desk_root_ctl_bind_settings(world, ctl, settings);
    desk_root_ctl_bind_status_spool(world, app, ctl, settings);
    desk_ctl_init(ctl, app);
    if (ctl->has_settings != 0u) (void)desk_ctl_settings_load(app, ctl, true);
    return DESK_APP_OK;
}

desk_app_rc desk_root_turn_ctl(desk_app *app, desk_ctl_state *ctl) {
    desk_app_rc turn_rc;
    desk_ctl_before_turn(app, ctl);
    turn_rc = desk_app_turn(app);
    desk_ctl_after_turn(app, ctl);
    return turn_rc;
}

static void desk_root_emit_lines(desk_root_world *world, core_str_t text) {
    size_t pos = 0u;
    while (pos < text.len) {
        size_t start = pos;
        while (pos < text.len && text.ptr[pos] != '\n') pos++;
        world->say(world->context, false, (core_str_t){text.ptr + start, pos - start});
        if (pos < text.len) pos++;
    }
}

static int64_t desk_root_status_now_sec(const desk_root_world *world) {
    ports_wall_time_t now = {0};
    if (world->wall.ops != NULL && world->wall.ops->now_utc(world->wall.ctx, &now) == PORTS_WALL_OK) {
        return now.sec;
    }
    return -1;
}

static bool desk_root_read_status_file(desk_root_world *world, const desk_root_settings *settings,
                                       desk_ctl_status_io *io_buf, size_t *out_len) {
    ports_kfs_t status_files = {0};
    ports_kfs_err_t read_rc;
    if (!world->open_place(world->context, DESK_ROOT_PLACE_STATUS, settings->status_dir, &status_files)) {
        return false;
    }
    read_rc = status_files.ops->read_all(status_files.ctx, settings->status_file,
                                         io_buf->raw, sizeof io_buf->raw, out_len);
    world->close_places(world->context);
    return read_rc == PORTS_KFS_OK;
}

static bool desk_root_copy_path(core_str_t src, char *dst, size_t cap) {
    if (src.ptr == NULL || src.len == 0u || src.len >= cap) return false;
    memcpy(dst, src.ptr, src.len);
    dst[src.len] = '\0';
    return true;
}

static void desk_root_append_net_status(desk_root_world *world, const desk_root_settings *settings,
                                        int64_t now_utc_s, core_buf_t *out) {
    char path_buf[DESK_ROOT_PATH_MAX + 1u];
    desk_ctl_net_input net;
    ports_kfs_t net_files = {0};
    memset(&net, 0, sizeof net);
    net.now_utc_s = now_utc_s;
    net.file_name = settings->net_counter_file;
    net.stat_port = world->ctl_stat;
    if (desk_root_copy_path(settings->net_counter_full, path_buf, sizeof path_buf)) {
        net.full_path = (core_str_t){path_buf, settings->net_counter_full.len};
    }
    if (world->open_place(world->context, DESK_ROOT_PLACE_STATUS, settings->net_counter_dir, &net_files)) {
        net.files = net_files;
        desk_ctl_put_net_status(&net, out);
        world->close_places(world->context);
        return;
    }
    desk_ctl_put_net_status(&net, out);
}

static int32_t desk_root_emit_status(desk_root_world *world, desk_ctl_status_io *io_buf,
                                     core_buf_t *out, bool running) {
    io_buf->out_len = core_buf_len(out);
    desk_root_emit_lines(world, core_buf_str(out));
    return running ? DESK_ROOT_EXIT_OK : DESK_ROOT_EXIT_FAILED;
}

int32_t desk_root_cmd_status(desk_root_world *world, const desk_root_settings *settings,
                             desk_ctl_status_io *io_buf) {
    core_buf_t out;
    size_t got = 0u;
    bool running;
    int64_t now_sec;
    if (world == NULL || settings == NULL || io_buf == NULL) return DESK_ROOT_EXIT_FAILED;
    if (!core_buf_init(&out, io_buf->out, sizeof io_buf->out)) return DESK_ROOT_EXIT_FAILED;
    now_sec = desk_root_status_now_sec(world);
    if (!desk_root_read_status_file(world, settings, io_buf, &got)) {
        (void)desk_ctl_eval_status_text((core_str_t){NULL, 0u}, -1, settings->status_max_age_s, &out);
        desk_root_append_net_status(world, settings, now_sec, &out);
        return desk_root_emit_status(world, io_buf, &out, false);
    }
    running = desk_ctl_eval_status_text((core_str_t){io_buf->raw, got}, now_sec,
                                        settings->status_max_age_s, &out);
    desk_root_append_net_status(world, settings, now_sec, &out);
    return desk_root_emit_status(world, io_buf, &out, running);
}

static int32_t desk_root_write_request(desk_root_world *world, const desk_root_settings *settings,
                                       uint8_t kind, uint32_t minutes) {
    ports_kfs_t spool_files = {0};
    desk_ctl_request_spec spec = {.site_name = settings->clear_site, .minutes = minutes, .kind = kind};
    bool wrote;
    if (kind == DESK_CTL_REQ_YES && !desk_root_yes_hashes(settings, spec.plan_hash, spec.text_hash)) return DESK_ROOT_EXIT_USAGE;
    if (!world->open_place(world->context, DESK_ROOT_PLACE_SPOOL, settings->spool_dir, &spool_files)) {
        desk_root_say_line(world, true, "desk_worker: failed to open spool");
        return DESK_ROOT_EXIT_FAILED;
    }
    wrote = desk_ctl_write_request(spool_files, world->wall, world->random, &spec);
    world->close_places(world->context);
    if (!wrote) {
        desk_root_say_line(world, true, "desk_worker: failed to write request");
        return DESK_ROOT_EXIT_FAILED;
    }
    return DESK_ROOT_EXIT_OK;
}

static uint8_t desk_root_request_kind(uint8_t mode) {
    if (mode == DESK_CTL_MODE_CLEAR) return DESK_CTL_REQ_CLEAR;
    if (mode == DESK_CTL_MODE_REST) return DESK_CTL_REQ_REST;
    if (mode == DESK_CTL_MODE_ENABLE) return DESK_CTL_REQ_ENABLE;
    if (mode == DESK_CTL_MODE_DISABLE) return DESK_CTL_REQ_DISABLE;
    if (mode == DESK_CTL_MODE_LOOK) return DESK_CTL_REQ_LOOK;
    if (mode == DESK_CTL_MODE_NOLOOK) return DESK_CTL_REQ_NOLOOK;
    if (mode == DESK_CTL_MODE_YES) return DESK_CTL_REQ_YES;
    if (mode == DESK_CTL_MODE_NOYES) return DESK_CTL_REQ_NOYES;
    return 0u;
}

int32_t desk_root_cmd_request(desk_root_world *world, const desk_root_settings *settings) {
    uint8_t kind;
    if (world == NULL || settings == NULL) return DESK_ROOT_EXIT_FAILED;
    kind = desk_root_request_kind(settings->mode);
    if (kind == 0u) return DESK_ROOT_EXIT_USAGE;
    return desk_root_write_request(world, settings, kind, settings->rest_minutes);
}

int32_t desk_root_cmd_clear(desk_root_world *world, const desk_root_settings *settings) {
    if (world == NULL || settings == NULL) return DESK_ROOT_EXIT_FAILED;
    return desk_root_write_request(world, settings, DESK_CTL_REQ_CLEAR, 0u);
}
