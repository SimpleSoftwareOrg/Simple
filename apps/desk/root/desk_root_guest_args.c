#include <string.h>
#include <unistd.h>

#include "apps/desk/root/desk_root.h"

enum {
    DESK_GUEST_FLAG_SOCKET = 1u << 4,
    DESK_GUEST_FLAG_SETTINGS = 1u << 15,
    DESK_GUEST_FLAG_PROGRAM = 1u << 23
};

static bool desk_guest_fail(core_buf_t *why, const char *text) {
    if (why != NULL) {
        core_buf_truncate(why, 0u);
        core_buf_put_str(why, core_str_from_cstr(text));
    }
    return false;
}

static bool desk_guest_path_clean(core_str_t path, size_t max_len) {
    if (path.ptr == NULL || path.len == 0u || path.len > max_len) return false;
    for (size_t idx = 0u; idx < path.len; idx++) {
        unsigned char byte = (unsigned char)path.ptr[idx];
        if (byte < 0x20u || byte == 0x7fu) return false;
    }
    return true;
}

static bool desk_guest_file_ok(core_str_t dir, core_str_t file) {
    return desk_guest_path_clean(dir, DESK_ROOT_PATH_MAX) && desk_ctl_kfs_name_ok(file);
}

static bool desk_guest_split_file(core_str_t full, char dir_buf[DESK_ROOT_PATH_MAX + 1u],
                                  core_str_t *out_dir, core_str_t *out_file) {
    size_t slash = full.len;
    if (full.len == 0u || full.len > DESK_ROOT_PATH_MAX) return false;
    while (slash > 0u && full.ptr[slash - 1u] != '/') slash--;
    if (slash == 0u) {
        memcpy(dir_buf, ".", 2u);
        *out_dir = (core_str_t){dir_buf, 1u};
        *out_file = full;
        return out_file->len > 0u;
    }
    size_t dir_len = slash == 1u ? 1u : slash - 1u;
    memcpy(dir_buf, full.ptr, dir_len);
    dir_buf[dir_len] = '\0';
    *out_dir = (core_str_t){dir_buf, dir_len};
    *out_file = (core_str_t){full.ptr + slash, full.len - slash};
    return out_file->len > 0u;
}

bool desk_root_validate_guest_args(const desk_root_settings *settings, core_buf_t *why) {
    if (settings == NULL) return desk_guest_fail(why, "missing settings");
    if (settings->settings_full.len == 0u ||
        !desk_guest_file_ok(settings->settings_dir, settings->settings_file)) {
        return desk_guest_fail(why, "bad settings path");
    }
    if (!desk_guest_path_clean(settings->guest_program, DESK_ROOT_PATH_MAX)) {
        return desk_guest_fail(why, "bad program path");
    }
    if (settings->socket_path.len > 0u &&
        !desk_guest_path_clean(settings->socket_path, QMP_SOCKET_PATH_MAX)) {
        return desk_guest_fail(why, "bad socket");
    }
    return settings->guest_media_dir.len == 0u || cbind_media_dir_ok(settings->guest_media_dir) ||
           desk_guest_fail(why, "bad guest media dir");
}

static bool desk_guest_set_settings(desk_root_settings *out, core_str_t val, core_buf_t *why) {
    if ((out->seen_mask & DESK_GUEST_FLAG_SETTINGS) != 0u) return desk_guest_fail(why, "duplicate option");
    out->seen_mask |= DESK_GUEST_FLAG_SETTINGS;
    out->settings_full = val;
    if (!desk_guest_split_file(val, out->settings_dir_buf, &out->settings_dir, &out->settings_file)) {
        return desk_guest_fail(why, "invalid settings path");
    }
    return true;
}

static bool desk_guest_set_program(desk_root_settings *out, core_str_t val, core_buf_t *why) {
    if ((out->seen_mask & DESK_GUEST_FLAG_PROGRAM) != 0u) return desk_guest_fail(why, "duplicate option");
    out->seen_mask |= DESK_GUEST_FLAG_PROGRAM;
    out->guest_program = val;
    return true;
}

static bool desk_guest_set_socket(desk_root_settings *out, core_str_t val, core_buf_t *why) {
    if ((out->seen_mask & DESK_GUEST_FLAG_SOCKET) != 0u) return desk_guest_fail(why, "duplicate option");
    out->seen_mask |= DESK_GUEST_FLAG_SOCKET;
    out->socket_path = val;
    return true;
}

static bool desk_guest_apply_flag(desk_root_settings *out, const char *flag, core_str_t val,
                                  core_buf_t *why) {
    if (strcmp(flag, "--settings") == 0) return desk_guest_set_settings(out, val, why);
    if (strcmp(flag, "--program") == 0) return desk_guest_set_program(out, val, why);
    if (strcmp(flag, "--socket") == 0) return desk_guest_set_socket(out, val, why);
    return desk_guest_fail(why, "unknown option");
}

bool desk_root_parse_guest_args(int32_t count, char **words, desk_root_settings *out, core_buf_t *why) {
    int32_t idx = 2;
    out->mode = DESK_CTL_MODE_GUEST_ARGS;
    while (idx < count) {
        if (words[idx] == NULL || idx + 1 >= count || words[idx + 1] == NULL) {
            return desk_guest_fail(why, "option missing value");
        }
        if (!desk_guest_apply_flag(out, words[idx], core_str_from_cstr(words[idx + 1]), why)) {
            return false;
        }
        idx += 2;
    }
    if ((out->seen_mask & DESK_GUEST_FLAG_SETTINGS) == 0u) {
        return desk_guest_fail(why, "missing --settings");
    }
    return desk_root_validate_guest_args(out, why);
}

static void desk_guest_say_fields(desk_root_world *world, const char *key, const char *reason) {
    char line[DESK_CTL_GUEST_KEY_MAX + DESK_CTL_REASON_MAX + 32u];
    core_buf_t out;
    if (world == NULL || world->say == NULL || reason == NULL) return;
    if (!core_buf_init(&out, line, sizeof line)) return;
    core_buf_put_str(&out, core_str_from_cstr("desk_worker: "));
    if (key != NULL && key[0] != '\0') {
        core_buf_put_str(&out, core_str_from_cstr(key));
        core_buf_put_str(&out, core_str_from_cstr(": "));
    }
    core_buf_put_str(&out, core_str_from_cstr(reason));
    if (!core_buf_overflow(&out)) world->say(world->context, true, core_buf_str(&out));
}

static void desk_guest_say_parse_error(desk_root_world *world, const desk_ctl_parse_err *error) {
    char line[96];
    core_buf_t out;
    if (error->key[0] != '\0') {
        desk_guest_say_fields(world, error->key, error->reason);
        return;
    }
    if (!core_buf_init(&out, line, sizeof line)) return;
    core_buf_put_str(&out, core_str_from_cstr("desk_worker: settings line "));
    core_buf_put_u64(&out, error->line);
    core_buf_put_str(&out, core_str_from_cstr(": "));
    core_buf_put_str(&out, core_str_from_cstr(error->reason));
    if (!core_buf_overflow(&out)) world->say(world->context, true, core_buf_str(&out));
}

static const char *desk_guest_stat_reason(desk_ctl_stat_rc kind, const desk_ctl_stat_info *info,
                                          uint32_t owner) {
    if (kind == DESK_CTL_STAT_SYMLINK) return "settings_symlink";
    if (kind != DESK_CTL_STAT_REGULAR) return "settings_unavailable";
    if (info->owner_uid != owner) return "settings_bad_owner";
    if ((info->mode & 0022u) != 0u) return "settings_writable_by_others";
    return NULL;
}

static bool desk_guest_check_file(desk_root_world *world, const desk_root_settings *settings) {
    desk_ctl_stat_info info = {0};
    char path[DESK_ROOT_PATH_MAX + 1u];
    const char *reason;
    uint32_t owner = settings->has_owner_uid != 0u ? settings->owner_uid : (uint32_t)geteuid();
    if (world->ctl_stat.ops == NULL || world->ctl_stat.ops->probe == NULL ||
        settings->settings_full.len == 0u || settings->settings_full.len > DESK_ROOT_PATH_MAX) {
        desk_guest_say_fields(world, NULL, "settings_unavailable");
        return false;
    }
    memcpy(path, settings->settings_full.ptr, settings->settings_full.len);
    path[settings->settings_full.len] = '\0';
    reason = desk_guest_stat_reason(world->ctl_stat.ops->probe(world->ctl_stat.context, path, &info),
                                    &info, owner);
    if (reason != NULL) {
        desk_guest_say_fields(world, NULL, reason);
        return false;
    }
    return true;
}

static bool desk_guest_read_file(desk_root_world *world, const desk_root_settings *settings,
                                 desk_root_guest_args_io *io_buf) {
    ports_kfs_t files = {0};
    ports_kfs_err_t read_rc;
    if (!world->open_place(world->context, DESK_ROOT_PLACE_SETTINGS, settings->settings_dir, &files)) {
        desk_guest_say_fields(world, NULL, "settings_read_failed");
        return false;
    }
    read_rc = files.ops->read_all(files.ctx, settings->settings_file, io_buf->settings_text,
                                  DESK_CTL_SETTINGS_FILE_MAX, &io_buf->settings_len);
    world->close_places(world->context);
    if (read_rc != PORTS_KFS_OK) {
        desk_guest_say_fields(world, NULL, "settings_read_failed");
        return false;
    }
    return true;
}

static bool desk_guest_parse(desk_root_world *world, const desk_root_settings *settings,
                             desk_root_guest_args_io *io_buf) {
    core_str_t text = {io_buf->settings_text, io_buf->settings_len};
    if (!desk_ctl_parse_settings(text, settings->verifier_secret_name, &io_buf->parsed,
                                 &io_buf->parse_error)) {
        desk_guest_say_parse_error(world, &io_buf->parse_error);
        return false;
    }
    return true;
}

static bool desk_guest_require(desk_root_world *world, const char *key, uint8_t present) {
    if (present != 0u) return true;
    desk_guest_say_fields(world, key, "missing");
    return false;
}

static bool desk_guest_resolve_required(desk_root_world *world, const desk_ctl_parsed *parsed,
                                        guest_launch_settings *launch) {
    if (!desk_guest_require(world, "guest_image_path", parsed->guest.has_image_path)) return false;
    if (!desk_guest_require(world, "guest_console_socket_path", parsed->guest.has_console_socket_path)) {
        return false;
    }
    if (!desk_guest_require(world, "guest_tap_name", parsed->guest.has_tap_name)) return false;
    if (!desk_guest_require(world, "guest_name", parsed->guest.has_guest_name)) return false;
    if (!desk_guest_require(world, "guest_memory_mib", parsed->guest.has_memory_mib)) return false;
    if (!desk_guest_require(world, "guest_cpu_count", parsed->guest.has_cpu_count)) return false;
    launch->image_path = parsed->guest.image_path;
    launch->console_socket_path = parsed->guest.console_socket_path;
    launch->tap_name = parsed->guest.tap_name;
    launch->guest_name = parsed->guest.guest_name;
    launch->memory_mib = parsed->guest.memory_mib;
    launch->cpu_count = parsed->guest.cpu_count;
    return true;
}

static bool desk_guest_default_monitor(desk_root_world *world, const desk_root_settings *settings,
                                       desk_root_guest_args_io *io_buf, guest_launch_settings *launch) {
    if (io_buf->parsed.guest.has_monitor_socket_path != 0u) {
        launch->monitor_socket_path = io_buf->parsed.guest.monitor_socket_path;
        return true;
    }
    if (settings->socket_path.len == 0u || settings->socket_path.len > GUEST_LAUNCH_PATH_BYTES_MAX) {
        desk_guest_say_fields(world, "guest_monitor_socket_path", "missing");
        return false;
    }
    memcpy(io_buf->monitor_default, settings->socket_path.ptr, settings->socket_path.len);
    io_buf->monitor_default[settings->socket_path.len] = '\0';
    launch->monitor_socket_path = io_buf->monitor_default;
    return true;
}

static bool desk_guest_default_shared(desk_root_world *world, const desk_root_settings *settings,
                                      desk_root_guest_args_io *io_buf, guest_launch_settings *launch) {
    if (io_buf->parsed.guest.has_shared_folder_path != 0u) {
        launch->shared_folder_path = io_buf->parsed.guest.shared_folder_path;
        return true;
    }
    if (io_buf->parsed.has_guest_media_dir != 0u) {
        launch->shared_folder_path = io_buf->parsed.guest_media_dir;
        return true;
    }
    if (settings->guest_media_dir.len == 0u || settings->guest_media_dir.len > GUEST_LAUNCH_PATH_BYTES_MAX) {
        desk_guest_say_fields(world, "guest_shared_folder_path", "missing");
        return false;
    }
    memcpy(io_buf->shared_default, settings->guest_media_dir.ptr, settings->guest_media_dir.len);
    io_buf->shared_default[settings->guest_media_dir.len] = '\0';
    launch->shared_folder_path = io_buf->shared_default;
    return true;
}

static void desk_guest_print(desk_root_world *world, const desk_root_settings *settings,
                             const char *buffer, uint32_t arg_count) {
    const char *cursor = buffer;
    world->say(world->context, false, settings->guest_program);
    for (uint32_t index = 0u; index < arg_count; index++) {
        size_t length = strlen(cursor);
        world->say(world->context, false, (core_str_t){cursor, length});
        cursor += length + 1u;
    }
}

static bool desk_guest_prepare_launch(desk_root_world *world, const desk_root_settings *settings,
                                      desk_root_guest_args_io *io_buf,
                                      guest_launch_settings *launch) {
    if (!desk_guest_check_file(world, settings)) return false;
    if (!desk_guest_read_file(world, settings, io_buf)) return false;
    if (!desk_guest_parse(world, settings, io_buf)) return false;
    if (!desk_guest_resolve_required(world, &io_buf->parsed, launch)) return false;
    if (!desk_guest_default_monitor(world, settings, io_buf, launch)) return false;
    return desk_guest_default_shared(world, settings, io_buf, launch);
}

int32_t desk_root_cmd_guest_args(desk_root_world *world, const desk_root_settings *settings,
                                 desk_root_guest_args_io *io_buf) {
    guest_launch_settings launch = {0};
    uint32_t arg_count = 0u;
    uint32_t status;
    if (world == NULL || settings == NULL || io_buf == NULL) return DESK_ROOT_EXIT_FAILED;
    if (!desk_guest_prepare_launch(world, settings, io_buf, &launch)) return DESK_ROOT_EXIT_FAILED;
    status = guest_gate_launch_arguments(&launch, io_buf->args_buffer, sizeof io_buf->args_buffer, &arg_count);
    if (status != GUEST_LAUNCH_OK) {
        desk_guest_say_fields(world, desk_ctl_guest_status_key(&launch, status),
                              desk_ctl_guest_reason(status));
        return DESK_ROOT_EXIT_FAILED;
    }
    desk_guest_print(world, settings, io_buf->args_buffer, arg_count);
    return DESK_ROOT_EXIT_OK;
}
