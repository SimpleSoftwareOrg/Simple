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
    DESK_FLAG_SETTINGS = 1u << 15,
    DESK_FLAG_STATUS = 1u << 16,
    DESK_FLAG_SPOOL = 1u << 17,
    DESK_FLAG_OWNER_UID = 1u << 18,
    DESK_FLAG_MAX_AGE = 1u << 19,
    DESK_FLAG_MEDIA = 1u << 20,
    DESK_FLAG_GUEST_MEDIA = 1u << 21,
    DESK_FLAG_NET_COUNTER = 1u << 22,
    DESK_FLAG_READER_SOCKET = 1u << 24,
    DESK_FLAG_GUEST_FOLDER = 1u << 25,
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
    settings->mode = DESK_CTL_MODE_SERVE;
    settings->club_path = core_str_from_cstr("/mcp");
    settings->guest_media_dir = core_str_from_cstr("/media");
    settings->club_secret_name = core_str_from_cstr("DESK_CLUB_TOKEN");
    settings->verifier_secret_name = core_str_from_cstr("DESK_VERIFIER_KEY");
    settings->display_width = DESK_APP_DEFAULT_WIDTH;
    settings->display_height = DESK_APP_DEFAULT_HEIGHT;
    settings->qmp_timeout_ms = GUESTMON_TIMEOUT_DEFAULT_MS;
    settings->verifier_timeout_s = DESK_APP_DEFAULT_VERIFIER_TIMEOUT_S;
    settings->status_max_age_s = DESK_CTL_STATUS_MAX_AGE_DEFAULT_S;
    settings->net_counter_full = core_str_from_cstr("/run/desk-net/refused");
    settings->net_counter_dir = core_str_from_cstr("/run/desk-net");
    settings->net_counter_file = core_str_from_cstr("refused");
    settings->guest_program = core_str_from_cstr("qemu-system-x86_64");
}

static bool desk_root_split_file(core_str_t full, char dir_buf[DESK_ROOT_PATH_MAX + 1u],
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

static bool desk_root_flag_eq(const char *arg, const char *flag) {
    return strcmp(arg, flag) == 0;
}

static bool desk_root_set_once(desk_root_settings *settings, uint32_t bit, core_buf_t *why) {
    if ((settings->seen_mask & bit) != 0u) return desk_root_fail(why, "duplicate option");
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

static bool desk_root_parse_u32(core_str_t text, uint32_t *out_val) {
    return desk_ctl_parse_u32_span((desk_ctl_span){text.ptr, text.len}, out_val);
}

static bool desk_root_apply_dir_flag(desk_root_settings *settings, const char *flag,
                                     core_str_t val, core_buf_t *why) {
    static const char *const names[5] = {"--data", "--blobs", "--shots", "--media-dir", "--guest-media-dir"};
    static const uint32_t bits[5] = {DESK_FLAG_DATA, DESK_FLAG_BLOBS, DESK_FLAG_SHOTS,
                                     DESK_FLAG_MEDIA, DESK_FLAG_GUEST_MEDIA};
    core_str_t *targets[5] = {&settings->data_dir, &settings->blobs_dir, &settings->shots_dir,
                              &settings->media_dir, &settings->guest_media_dir};
    for (size_t idx = 0u; idx < 5u; idx++) {
        if (desk_root_flag_eq(flag, names[idx])) {
            return desk_root_set_str(settings, bits[idx], targets[idx], val) ||
                   desk_root_fail(why, "duplicate option");
        }
    }
    return false;
}

static bool desk_root_apply_path(desk_root_settings *settings, const char *flag,
                                 core_str_t val, core_buf_t *why) {
    if (desk_root_flag_eq(flag, "--credentials")) {
        return desk_root_set_once(settings, DESK_FLAG_CREDS, why) &&
               (desk_root_split_file(val, settings->creds_dir_buf, &settings->creds_dir, &settings->creds_file) ||
                desk_root_fail(why, "invalid credentials path"));
    }
    return desk_root_apply_dir_flag(settings, flag, val, why);
}

static bool desk_root_apply_ctl_path(desk_root_settings *settings, const char *flag,
                                     core_str_t val, core_buf_t *why) {
    if (desk_root_flag_eq(flag, "--settings")) {
        if (!desk_root_set_once(settings, DESK_FLAG_SETTINGS, why)) return false;
        settings->settings_full = val;
        return desk_root_split_file(val, settings->settings_dir_buf, &settings->settings_dir,
                                    &settings->settings_file) ||
               desk_root_fail(why, "invalid settings path");
    }
    if (desk_root_flag_eq(flag, "--status")) {
        return desk_root_set_once(settings, DESK_FLAG_STATUS, why) &&
               (desk_root_split_file(val, settings->status_dir_buf, &settings->status_dir,
                                     &settings->status_file) ||
                desk_root_fail(why, "invalid status path"));
    }
    return desk_root_flag_eq(flag, "--spool") &&
           (desk_root_set_str(settings, DESK_FLAG_SPOOL, &settings->spool_dir, val) ||
            desk_root_fail(why, "duplicate option"));
}

static bool desk_root_apply_endpoint(desk_root_settings *settings, const char *flag,
                                     core_str_t val, core_buf_t *why) {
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

static bool desk_root_apply_names(desk_root_settings *settings, const char *flag,
                                  core_str_t val, core_buf_t *why) {
    if (desk_root_flag_eq(flag, "--reader-socket")) {
        return desk_root_set_str(settings, DESK_FLAG_READER_SOCKET, &settings->reader_socket, val) ||
               desk_root_fail(why, "duplicate option");
    }
    if (desk_root_flag_eq(flag, "--guest-folder")) {
        return desk_root_set_str(settings, DESK_FLAG_GUEST_FOLDER, &settings->guest_folder, val) ||
               desk_root_fail(why, "duplicate option");
    }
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

static bool desk_root_apply_num(desk_root_settings *settings, const char *flag,
                                core_str_t val, core_buf_t *why) {
    const char *names[6] = {"--lock-uid", "--width", "--height", "--verifier-timeout",
                            "--qmp-timeout", "--owner-uid"};
    uint32_t bits[6] = {DESK_FLAG_LOCK_UID, DESK_FLAG_WIDTH, DESK_FLAG_HEIGHT,
                        DESK_FLAG_VERIFIER_TIMEOUT, DESK_FLAG_QMP_TIMEOUT, DESK_FLAG_OWNER_UID};
    uint32_t *targets[6] = {&settings->lock_uid, &settings->display_width, &settings->display_height,
                            &settings->verifier_timeout_s, &settings->qmp_timeout_ms, &settings->owner_uid};
    for (size_t idx = 0u; idx < 6u; idx++) {
        if (desk_root_flag_eq(flag, names[idx])) {
            if (!desk_root_set_num(settings, bits[idx], targets[idx], val)) {
                return desk_root_fail(why, "invalid option");
            }
            if (bits[idx] == DESK_FLAG_OWNER_UID) settings->has_owner_uid = 1u;
            return true;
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

static bool desk_root_apply_flag(desk_root_settings *settings, const char *flag,
                                 const char *value, core_buf_t *why) {
    static const char *const path_flags[6] = {"--data", "--blobs", "--shots", "--media-dir",
                                              "--guest-media-dir", "--credentials"};
    static const char *const ctl_flags[3] = {"--settings", "--status", "--spool"};
    static const char *const end_flags[4] = {"--socket", "--lock", "--club-host", "--club-path"};
    static const char *const name_flags[4] = {"--reader-socket", "--guest-folder", "--club-secret", "--verifier-secret"};
    core_str_t val = core_str_from_cstr(value);
    if (desk_root_flag_in(flag, path_flags, 6u)) return desk_root_apply_path(settings, flag, val, why);
    if (desk_root_flag_in(flag, ctl_flags, 3u)) return desk_root_apply_ctl_path(settings, flag, val, why);
    if (desk_root_flag_in(flag, end_flags, 4u)) return desk_root_apply_endpoint(settings, flag, val, why);
    if (desk_root_flag_in(flag, name_flags, 4u)) return desk_root_apply_names(settings, flag, val, why);
    return desk_root_apply_num(settings, flag, val, why);
}

static bool desk_root_path_clean(core_str_t path, size_t max_len) {
    if (path.ptr == NULL || path.len == 0u || path.len > max_len) return false;
    for (size_t idx = 0u; idx < path.len; idx++) {
        if ((unsigned char)path.ptr[idx] < 0x20u || (unsigned char)path.ptr[idx] == 0x7fu) return false;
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

static bool desk_root_opt_file_ok(core_str_t dir, core_str_t file) {
    return desk_root_path_clean(dir, DESK_ROOT_PATH_MAX) && desk_ctl_kfs_name_ok(file);
}

static bool desk_root_validate_dir_opt(core_str_t path, core_buf_t *why, const char *msg) {
    return path.len == 0u || desk_root_path_clean(path, DESK_ROOT_PATH_MAX) || desk_root_fail(why, msg);
}

static bool desk_root_validate_ctl_paths(const desk_root_settings *settings, core_buf_t *why) {
    if (settings->settings_full.len > 0u && !desk_root_opt_file_ok(settings->settings_dir, settings->settings_file)) {
        return desk_root_fail(why, "bad settings path");
    }
    if (settings->status_file.len > 0u && !desk_root_opt_file_ok(settings->status_dir, settings->status_file)) {
        return desk_root_fail(why, "bad status path");
    }
    if (!desk_root_validate_dir_opt(settings->spool_dir, why, "bad spool dir")) return false;
    if (!desk_root_validate_dir_opt(settings->media_dir, why, "bad media dir")) return false;
    if (!desk_root_validate_dir_opt(settings->guest_folder, why, "bad guest folder")) return false;
    return settings->guest_media_dir.len == 0u || cbind_media_dir_ok(settings->guest_media_dir) ||
           desk_root_fail(why, "bad guest media dir");
}

static bool desk_root_validate_paths(const desk_root_settings *settings, core_buf_t *why) {
    if (!desk_root_path_clean(settings->data_dir, DESK_ROOT_PATH_MAX)) return desk_root_fail(why, "bad data dir");
    if (!desk_root_path_clean(settings->blobs_dir, DESK_ROOT_PATH_MAX)) return desk_root_fail(why, "bad blobs dir");
    if (!desk_root_shots_ok(settings->shots_dir)) return desk_root_fail(why, "bad shots dir");
    if (!desk_root_path_clean(settings->creds_dir, DESK_ROOT_PATH_MAX) ||
        !desk_ctl_kfs_name_ok(settings->creds_file)) {
        return desk_root_fail(why, "bad credentials path");
    }
    if (!desk_root_path_clean(settings->socket_path, QMP_SOCKET_PATH_MAX)) return desk_root_fail(why, "bad socket");
    if (settings->reader_socket.len > 0u && !desk_root_path_clean(settings->reader_socket, QMP_SOCKET_PATH_MAX)) {
        return desk_root_fail(why, "bad reader socket");
    }
    if (!desk_root_path_clean(settings->lock_path, CONSOLELOCK_PATH_MAX)) return desk_root_fail(why, "bad lock path");
    return desk_root_validate_ctl_paths(settings, why);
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

static bool desk_root_validate_status_mode(const desk_root_settings *settings, core_buf_t *why) {
    if (settings->status_file.len == 0u || !desk_root_path_clean(settings->status_dir, DESK_ROOT_PATH_MAX) ||
        !desk_ctl_kfs_name_ok(settings->status_file)) {
        return desk_root_fail(why, "bad status path");
    }
    if (settings->status_max_age_s == 0u || settings->status_max_age_s > DESK_CTL_STATUS_MAX_AGE_LIMIT_S) {
        return desk_root_fail(why, "bad max age");
    }
    if (settings->net_counter_file.len == 0u ||
        !desk_root_path_clean(settings->net_counter_dir, DESK_ROOT_PATH_MAX) ||
        !desk_ctl_kfs_name_ok(settings->net_counter_file)) {
        return desk_root_fail(why, "bad net counter path");
    }
    return true;
}

bool desk_root_yes_hashes(const desk_root_settings *settings, uint8_t plan[WORK_HASH_BYTES], uint8_t content[WORK_HASH_BYTES]) {
    return desk_ctl_parse_hex_bytes((desk_ctl_span){settings->yes_plan.ptr, settings->yes_plan.len}, plan, WORK_HASH_BYTES) &&
           desk_ctl_parse_hex_bytes((desk_ctl_span){settings->yes_content.ptr, settings->yes_content.len}, content, WORK_HASH_BYTES);
}

static bool desk_root_validate_site_mode(const desk_root_settings *settings, core_buf_t *why) {
    uint8_t hash[WORK_HASH_BYTES];
    if (!desk_ctl_site_name_ok(settings->clear_site)) return desk_root_fail(why, "bad site name");
    if (settings->mode == DESK_CTL_MODE_REST &&
        (settings->rest_minutes < DESK_CTL_REST_MIN_MINUTES ||
         settings->rest_minutes > DESK_CTL_REST_MAX_MINUTES)) {
        return desk_root_fail(why, "bad rest minutes");
    }
    if (settings->mode == DESK_CTL_MODE_YES && !desk_root_yes_hashes(settings, hash, hash)) return desk_root_fail(why, "bad hash");
    return desk_root_path_clean(settings->spool_dir, DESK_ROOT_PATH_MAX) ||
           desk_root_fail(why, "bad spool dir");
}

static bool desk_root_is_site_mode(uint8_t mode) {
    return mode == DESK_CTL_MODE_CLEAR || mode == DESK_CTL_MODE_REST ||
           mode == DESK_CTL_MODE_ENABLE || mode == DESK_CTL_MODE_DISABLE ||
           mode == DESK_CTL_MODE_LOOK || mode == DESK_CTL_MODE_NOLOOK ||
           mode == DESK_CTL_MODE_YES || mode == DESK_CTL_MODE_NOYES;
}

bool desk_root_validate_settings(const desk_root_settings *settings, core_buf_t *why) {
    if (settings == NULL) return desk_root_fail(why, "missing settings");
    if (settings->mode == DESK_CTL_MODE_STATUS) return desk_root_validate_status_mode(settings, why);
    if (settings->mode == DESK_CTL_MODE_GUEST_ARGS) return desk_root_validate_guest_args(settings, why);
    if (desk_root_is_site_mode(settings->mode)) return desk_root_validate_site_mode(settings, why);
    if (!desk_root_validate_paths(settings, why) || !desk_root_validate_club(settings, why)) return false;
    return desk_root_validate_limits(settings, why);
}

static bool desk_root_apply_status_flag(desk_root_settings *out, const char *flag,
                                        core_str_t val, core_buf_t *why) {
    if (desk_root_flag_eq(flag, "--status")) return desk_root_apply_ctl_path(out, "--status", val, why);
    if (desk_root_flag_eq(flag, "--max-age")) {
        return desk_root_set_num(out, DESK_FLAG_MAX_AGE, &out->status_max_age_s, val) ||
               desk_root_fail(why, "invalid max-age");
    }
    if (desk_root_flag_eq(flag, "--net-counter")) {
        if (!desk_root_set_once(out, DESK_FLAG_NET_COUNTER, why)) return false;
        out->net_counter_full = val;
        return desk_root_split_file(val, out->net_counter_dir_buf, &out->net_counter_dir,
                                    &out->net_counter_file) ||
               desk_root_fail(why, "invalid net counter path");
    }
    return desk_root_fail(why, "unknown option");
}

static bool desk_root_parse_status_args(int32_t count, char **words,
                                        desk_root_settings *out, core_buf_t *why) {
    int32_t idx = 2;
    out->mode = DESK_CTL_MODE_STATUS;
    while (idx < count) {
        if (words[idx] == NULL || idx + 1 >= count || words[idx + 1] == NULL) {
            return desk_root_fail(why, "option missing value");
        }
        if (!desk_root_apply_status_flag(out, words[idx], core_str_from_cstr(words[idx + 1]), why)) {
            return false;
        }
        idx += 2;
    }
    return desk_root_validate_settings(out, why);
}

static bool desk_root_parse_site_options(int32_t count, char **words,
                                         desk_root_settings *out, core_buf_t *why) {
    int32_t idx = out->mode == DESK_CTL_MODE_REST ? 4 : 3;
    if (out->mode == DESK_CTL_MODE_YES) idx = 5;
    while (idx < count) {
        if (words[idx] == NULL || idx + 1 >= count || words[idx + 1] == NULL) {
            return desk_root_fail(why, "option missing value");
        }
        if (!desk_root_flag_eq(words[idx], "--spool")) return desk_root_fail(why, "unknown option");
        if (!desk_root_apply_ctl_path(out, "--spool", core_str_from_cstr(words[idx + 1]), why)) return false;
        idx += 2;
    }
    return desk_root_validate_settings(out, why);
}

static bool desk_root_parse_switch_args(int32_t count, char **words,
                                        desk_root_settings *out, core_buf_t *why) {
    if (count < 3 || words[2] == NULL) return desk_root_fail(why, "usage: desk_worker enable|disable|look|nolook|noyes SITE --spool DIR");
    out->clear_site = core_str_from_cstr(words[2]);
    return desk_root_parse_site_options(count, words, out, why);
}

static bool desk_root_parse_rest_args(int32_t count, char **words,
                                      desk_root_settings *out, core_buf_t *why) {
    uint32_t minutes = 0u;
    if (count < 4 || words[2] == NULL || words[3] == NULL) {
        return desk_root_fail(why, "usage: desk_worker rest SITE MINUTES --spool DIR");
    }
    if (!desk_root_parse_u32(core_str_from_cstr(words[3]), &minutes)) {
        return desk_root_fail(why, "bad rest minutes");
    }
    out->clear_site = core_str_from_cstr(words[2]);
    out->rest_minutes = minutes;
    return desk_root_parse_site_options(count, words, out, why);
}

static bool desk_root_parse_yes_args(int32_t count, char **words, desk_root_settings *out, core_buf_t *why) {
    if (count < 5 || words[2] == NULL || words[3] == NULL || words[4] == NULL) {
        return desk_root_fail(why, "usage: desk_worker yes SITE PLAN_SHA256 CONTENT_SHA256 --spool DIR");
    }
    out->clear_site = core_str_from_cstr(words[2]);
    out->yes_plan = core_str_from_cstr(words[3]);
    out->yes_content = core_str_from_cstr(words[4]);
    return desk_root_parse_site_options(count, words, out, why);
}

static bool desk_root_parse_serve_args(int32_t count, char **words,
                                       desk_root_settings *out, core_buf_t *why) {
    int32_t idx = 2;
    out->mode = DESK_CTL_MODE_SERVE;
    while (idx < count) {
        if (words[idx] == NULL || idx + 1 >= count || words[idx + 1] == NULL) {
            return desk_root_fail(why, "option missing value");
        }
        if (!desk_root_apply_flag(out, words[idx], words[idx + 1], why)) return false;
        idx += 2;
    }
    if ((out->seen_mask & DESK_FLAGS_REQUIRED) != DESK_FLAGS_REQUIRED) {
        return desk_root_fail(why, "missing required option");
    }
    return desk_root_validate_settings(out, why);
}

static bool desk_root_site_mode_of(const char *word, uint8_t *out_mode) {
    if (strcmp(word, "clear") == 0) *out_mode = DESK_CTL_MODE_CLEAR;
    else if (strcmp(word, "enable") == 0) *out_mode = DESK_CTL_MODE_ENABLE;
    else if (strcmp(word, "disable") == 0) *out_mode = DESK_CTL_MODE_DISABLE;
    else if (strcmp(word, "rest") == 0) *out_mode = DESK_CTL_MODE_REST;
    else if (strcmp(word, "look") == 0) *out_mode = DESK_CTL_MODE_LOOK;
    else if (strcmp(word, "nolook") == 0) *out_mode = DESK_CTL_MODE_NOLOOK;
    else if (strcmp(word, "yes") == 0) *out_mode = DESK_CTL_MODE_YES;
    else if (strcmp(word, "noyes") == 0) *out_mode = DESK_CTL_MODE_NOYES;
    else return false;
    return true;
}

bool desk_root_parse_args(int32_t count, char **words, desk_root_settings *out, core_buf_t *why) {
    uint8_t site_mode = 0u;
    if (out == NULL || words == NULL || count < 2 || words[1] == NULL) {
        return desk_root_fail(why, "usage: desk_worker serve|status|clear|rest|enable|disable|look|nolook|yes|noyes ...");
    }
    desk_root_defaults(out);
    if (strcmp(words[1], "serve") == 0) return desk_root_parse_serve_args(count, words, out, why);
    if (strcmp(words[1], "status") == 0) return desk_root_parse_status_args(count, words, out, why);
    if (strcmp(words[1], "guest-args") == 0) return desk_root_parse_guest_args(count, words, out, why);
    if (!desk_root_site_mode_of(words[1], &site_mode)) {
        return desk_root_fail(why, "usage: desk_worker serve|status|clear|rest|enable|disable|look|nolook|yes|noyes ...");
    }
    out->mode = site_mode;
    if (site_mode == DESK_CTL_MODE_REST) return desk_root_parse_rest_args(count, words, out, why);
    if (site_mode == DESK_CTL_MODE_YES) return desk_root_parse_yes_args(count, words, out, why);
    return desk_root_parse_switch_args(count, words, out, why);
}
