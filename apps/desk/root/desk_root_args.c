#include <string.h>

#include "apps/desk/root/desk_root.h"
#include "lib/fmt/url/url.h"

enum {
    DESK_FLAG_DATA = 1u << 0,
    DESK_FLAG_BLOBS = 1u << 1,
    DESK_FLAG_SHOTS = 1u << 2,
    DESK_FLAG_CREDS = 1u << 3,
    DESK_FLAG_SOCKET = 1u << 4,
    DESK_FLAG_LOCK = 1u << 5,
    DESK_FLAG_LOCK_UID = 1u << 6,
    DESK_FLAG_CLUB_HOST = 1u << 7,
    DESK_FLAG_CLUB_PATH = 1u << 8,
    DESK_FLAG_CLUB_SECRET = 1u << 9,
    DESK_FLAG_VERIFIER_SECRET = 1u << 10,
    DESK_FLAG_WIDTH = 1u << 11,
    DESK_FLAG_HEIGHT = 1u << 12,
    DESK_FLAG_VERIFIER_TIMEOUT = 1u << 13,
    DESK_FLAG_QMP_TIMEOUT = 1u << 14,
    DESK_FLAGS_REQUIRED = 0xFFu
};

static bool desk_root_fail(core_buf_t *why, const char *text) {
    if (why != NULL) {
        core_buf_truncate(why, 0u);
        core_buf_put_str(why, core_str_from_cstr(text));
    }
    return false;
}

void desk_root_defaults(desk_root_settings *settings) {
    memset(settings, 0, sizeof *settings);
    settings->club_path = core_str_from_cstr("/mcp");
    settings->club_secret_name = core_str_from_cstr("DESK_CLUB_TOKEN");
    settings->verifier_secret_name = core_str_from_cstr("DESK_VERIFIER_KEY");
    settings->display_width = DESK_APP_DEFAULT_WIDTH;
    settings->display_height = DESK_APP_DEFAULT_HEIGHT;
    settings->qmp_timeout_ms = GUESTMON_TIMEOUT_DEFAULT_MS;
    settings->verifier_timeout_s = DESK_APP_DEFAULT_VERIFIER_TIMEOUT_S;
}

static bool desk_root_parse_u32(core_str_t text, uint32_t *out_val) {
    uint64_t accum = 0u;
    if (text.ptr == NULL || text.len == 0u || text.len > 10u) return false;
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = (unsigned char)text.ptr[idx];
        if (byte < '0' || byte > '9') return false;
        accum = accum * 10u + (uint64_t)(byte - '0');
        if (accum > UINT32_MAX) return false;
    }
    uint32_t narrowed = 0u;
    memcpy(&narrowed, &accum, sizeof narrowed);
    *out_val = narrowed;
    return true;
}

static bool desk_root_split_creds(desk_root_settings *settings, core_str_t full, core_buf_t *why) {
    size_t slash = full.len;
    if (full.len == 0u || full.len > DESK_ROOT_PATH_MAX) return desk_root_fail(why, "invalid credentials path");
    while (slash > 0u && full.ptr[slash - 1u] != '/') slash--;
    if (slash == 0u) {
        memcpy(settings->creds_dir_buf, ".", 2u);
        settings->creds_dir = (core_str_t){settings->creds_dir_buf, 1u};
        settings->creds_file = full;
        return settings->creds_file.len > 0u;
    }
    size_t dir_len = slash == 1u ? 1u : slash - 1u;
    memcpy(settings->creds_dir_buf, full.ptr, dir_len);
    settings->creds_dir_buf[dir_len] = '\0';
    settings->creds_dir = (core_str_t){settings->creds_dir_buf, dir_len};
    settings->creds_file = (core_str_t){full.ptr + slash, full.len - slash};
    return settings->creds_file.len > 0u || desk_root_fail(why, "credentials path has no file name");
}

static bool desk_root_flag_eq(const char *arg, const char *flag) {
    return strcmp(arg, flag) == 0;
}

static bool desk_root_set_once(desk_root_settings *settings, uint32_t bit, core_buf_t *why) {
    if ((settings->seen_mask & bit) != 0u) {
        return desk_root_fail(why, "duplicate option");
    }
    settings->seen_mask |= bit;
    return true;
}

static bool desk_root_set_str(desk_root_settings *settings, uint32_t bit, core_str_t *dst,
                              core_str_t val) {
    if ((settings->seen_mask & bit) != 0u) return false;
    settings->seen_mask |= bit;
    *dst = val;
    return true;
}

static bool desk_root_apply_path(desk_root_settings *settings, const char *flag, core_str_t val, core_buf_t *why) {
    if (desk_root_flag_eq(flag, "--data")) {
        return desk_root_set_str(settings, DESK_FLAG_DATA, &settings->data_dir, val) ||
               desk_root_fail(why, "duplicate option");
    }
    if (desk_root_flag_eq(flag, "--blobs")) {
        return desk_root_set_str(settings, DESK_FLAG_BLOBS, &settings->blobs_dir, val) ||
               desk_root_fail(why, "duplicate option");
    }
    if (desk_root_flag_eq(flag, "--shots")) {
        return desk_root_set_str(settings, DESK_FLAG_SHOTS, &settings->shots_dir, val) ||
               desk_root_fail(why, "duplicate option");
    }
    return desk_root_flag_eq(flag, "--credentials") &&
           desk_root_set_once(settings, DESK_FLAG_CREDS, why) &&
           desk_root_split_creds(settings, val, why);
}

static bool desk_root_apply_endpoint(desk_root_settings *settings, const char *flag, core_str_t val, core_buf_t *why) {
    if (desk_root_flag_eq(flag, "--socket")) {
        return desk_root_set_str(settings, DESK_FLAG_SOCKET, &settings->socket_path, val) ||
               desk_root_fail(why, "duplicate option");
    }
    if (desk_root_flag_eq(flag, "--lock")) {
        return desk_root_set_str(settings, DESK_FLAG_LOCK, &settings->lock_path, val) ||
               desk_root_fail(why, "duplicate option");
    }
    if (desk_root_flag_eq(flag, "--club-host")) {
        return desk_root_set_str(settings, DESK_FLAG_CLUB_HOST, &settings->club_host, val) ||
               desk_root_fail(why, "duplicate option");
    }
    return desk_root_flag_eq(flag, "--club-path") &&
           (desk_root_set_str(settings, DESK_FLAG_CLUB_PATH, &settings->club_path, val) ||
            desk_root_fail(why, "duplicate option"));
}

static bool desk_root_apply_names(desk_root_settings *settings, const char *flag, core_str_t val, core_buf_t *why) {
    if (desk_root_flag_eq(flag, "--club-secret")) {
        return desk_root_set_str(settings, DESK_FLAG_CLUB_SECRET, &settings->club_secret_name, val) ||
               desk_root_fail(why, "duplicate option");
    }
    return desk_root_flag_eq(flag, "--verifier-secret") &&
           (desk_root_set_str(settings, DESK_FLAG_VERIFIER_SECRET, &settings->verifier_secret_name, val) ||
            desk_root_fail(why, "duplicate option"));
}

static bool desk_root_set_num(desk_root_settings *settings, uint32_t bit, uint32_t *target,
                              core_str_t val) {
    if ((settings->seen_mask & bit) != 0u) return false;
    settings->seen_mask |= bit;
    return desk_root_parse_u32(val, target);
}

static bool desk_root_apply_num(desk_root_settings *settings, const char *flag, core_str_t val, core_buf_t *why) {
    const char *names[5] = {"--lock-uid", "--width", "--height", "--verifier-timeout", "--qmp-timeout"};
    uint32_t bits[5] = {DESK_FLAG_LOCK_UID, DESK_FLAG_WIDTH, DESK_FLAG_HEIGHT,
                        DESK_FLAG_VERIFIER_TIMEOUT, DESK_FLAG_QMP_TIMEOUT};
    uint32_t *targets[5] = {&settings->lock_uid, &settings->display_width, &settings->display_height,
                            &settings->verifier_timeout_s, &settings->qmp_timeout_ms};
    for (size_t idx = 0u; idx < 5u; idx++) {
        if (desk_root_flag_eq(flag, names[idx])) {
            return desk_root_set_num(settings, bits[idx], targets[idx], val) ||
                   desk_root_fail(why, "invalid option");
        }
    }
    return desk_root_fail(why, "unknown option");
}

static bool desk_root_flag_in(const char *flag, const char *const *names, size_t count) {
    for (size_t idx = 0u; idx < count; idx++) {
        if (desk_root_flag_eq(flag, names[idx])) return true;
    }
    return false;
}

static bool desk_root_apply_flag(desk_root_settings *settings, const char *flag, const char *value, core_buf_t *why) {
    static const char *const path_flags[4] = {"--data", "--blobs", "--shots", "--credentials"};
    static const char *const end_flags[4] = {"--socket", "--lock", "--club-host", "--club-path"};
    static const char *const name_flags[2] = {"--club-secret", "--verifier-secret"};
    core_str_t val = core_str_from_cstr(value);
    if (desk_root_flag_in(flag, path_flags, 4u)) return desk_root_apply_path(settings, flag, val, why);
    if (desk_root_flag_in(flag, end_flags, 4u)) return desk_root_apply_endpoint(settings, flag, val, why);
    if (desk_root_flag_in(flag, name_flags, 2u)) return desk_root_apply_names(settings, flag, val, why);
    return desk_root_apply_num(settings, flag, val, why);
}

static bool desk_root_path_clean(core_str_t path, size_t max_len) {
    if (path.ptr == NULL || path.len == 0u || path.len > max_len) return false;
    for (size_t idx = 0u; idx < path.len; idx++) {
        if ((unsigned char)path.ptr[idx] < 0x20u || (unsigned char)path.ptr[idx] == 0x7fu) return false;
    }
    return true;
}

static bool desk_root_kfs_name_ok(core_str_t name) {
    if (name.ptr == NULL || name.len == 0u || name.len > PORTS_KFS_NAME_MAX) return false;
    if (name.ptr[0] == '.') return false;
    for (size_t idx = 0u; idx < name.len; idx++) {
        unsigned char byte = (unsigned char)name.ptr[idx];
        if (byte == '/' || byte < 0x20u || byte == 0x7fu) return false;
    }
    return true;
}

static bool desk_root_shots_ok(core_str_t path) {
    if (!desk_root_path_clean(path, GUESTMON_DIR_MAX)) return false;
    if (path.len > 1u && path.ptr[path.len - 1u] == '/') return false;
    for (size_t idx = 0u; idx < path.len; idx++) {
        if (path.ptr[idx] == '"' || path.ptr[idx] == '\\') return false;
    }
    return true;
}

static bool desk_root_validate_paths(const desk_root_settings *settings, core_buf_t *why) {
    if (!desk_root_path_clean(settings->data_dir, DESK_ROOT_PATH_MAX)) return desk_root_fail(why, "bad data dir");
    if (!desk_root_path_clean(settings->blobs_dir, DESK_ROOT_PATH_MAX)) return desk_root_fail(why, "bad blobs dir");
    if (!desk_root_shots_ok(settings->shots_dir)) return desk_root_fail(why, "bad shots dir");
    if (!desk_root_path_clean(settings->creds_dir, DESK_ROOT_PATH_MAX) ||
        !desk_root_kfs_name_ok(settings->creds_file)) {
        return desk_root_fail(why, "bad credentials path");
    }
    if (!desk_root_path_clean(settings->socket_path, QMP_SOCKET_PATH_MAX)) return desk_root_fail(why, "bad socket");
    if (!desk_root_path_clean(settings->lock_path, CONSOLELOCK_PATH_MAX)) return desk_root_fail(why, "bad lock path");
    return true;
}

static bool desk_root_validate_club(const desk_root_settings *settings, core_buf_t *why) {
    if (!http_host_valid(settings->club_host)) return desk_root_fail(why, "bad club host");
    if (settings->club_path.len == 0u || settings->club_path.len > WORK_CLUB_PATH_MAX ||
        settings->club_path.ptr[0] != '/') {
        return desk_root_fail(why, "bad club path");
    }
    if (!desk_app_secret_name_ok(settings->club_secret_name) ||
        !desk_app_secret_name_ok(settings->verifier_secret_name)) {
        return desk_root_fail(why, "bad secret name");
    }
    if (settings->club_secret_name.len == settings->verifier_secret_name.len &&
        memcmp(settings->club_secret_name.ptr, settings->verifier_secret_name.ptr,
               settings->club_secret_name.len) == 0) {
        return desk_root_fail(why, "secret names must differ");
    }
    return true;
}

static bool desk_root_validate_limits(const desk_root_settings *settings, core_buf_t *why) {
    if (settings->display_width == 0u || settings->display_width > GUEST_FRAME_DIM_MAX ||
        settings->display_height == 0u || settings->display_height > GUEST_FRAME_DIM_MAX) {
        return desk_root_fail(why, "bad display dimensions");
    }
    if (settings->verifier_timeout_s == 0u || settings->verifier_timeout_s > DESK_APP_VERIFIER_TIMEOUT_MAX_S) {
        return desk_root_fail(why, "bad verifier timeout");
    }
    if (settings->qmp_timeout_ms < GUESTMON_TIMEOUT_MIN_MS || settings->qmp_timeout_ms > GUESTMON_TIMEOUT_MAX_MS) {
        return desk_root_fail(why, "bad qmp timeout");
    }
    return true;
}

bool desk_root_validate_settings(const desk_root_settings *settings, core_buf_t *why) {
    if (settings == NULL) return desk_root_fail(why, "missing settings");
    if (!desk_root_validate_paths(settings, why) || !desk_root_validate_club(settings, why)) return false;
    return desk_root_validate_limits(settings, why);
}

static bool desk_root_args_head_ok(int32_t count, char **words, desk_root_settings *out) {
    return out != NULL && words != NULL && count >= 2 && words[1] != NULL && strcmp(words[1], "serve") == 0;
}

bool desk_root_parse_args(int32_t count, char **words, desk_root_settings *out, core_buf_t *why) {
    int32_t index = 2;
    if (!desk_root_args_head_ok(count, words, out)) {
        return desk_root_fail(why, "usage: desk_worker serve --data D --blobs D --shots D --credentials P "
                                   "--socket P --lock P --lock-uid U --club-host H");
    }
    desk_root_defaults(out);
    while (index < count) {
        if (words[index] == NULL || index + 1 >= count || words[index + 1] == NULL) {
            return desk_root_fail(why, "option missing value");
        }
        if (!desk_root_apply_flag(out, words[index], words[index + 1], why)) return false;
        index += 2;
    }
    if ((out->seen_mask & DESK_FLAGS_REQUIRED) != DESK_FLAGS_REQUIRED) {
        return desk_root_fail(why, "missing required option");
    }
    return desk_root_validate_settings(out, why);
}
