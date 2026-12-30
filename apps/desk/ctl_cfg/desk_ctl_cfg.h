#ifndef APPS_DESK_CTL_CFG_DESK_CTL_CFG_H
#define APPS_DESK_CTL_CFG_DESK_CTL_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/desk/app/desk_app.h"
#include "apps/desk/guest_cfg/guest_cfg.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/hex.h"
#include "lib/base/core/str.h"
#include "lib/fmt/playbook/playbook.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"

enum {
    DESK_CTL_SETTINGS_FILE_MAX = 32768,
    DESK_CTL_LINE_MAX = 160,
    DESK_CTL_REQ_FILE_MAX = 160,
    DESK_CTL_STATUS_BUF_MAX = 8192,
    DESK_CTL_SITES_MAX = 32,
    DESK_CTL_LANDMARKS_MAX = 32,
    DESK_CTL_CLASSES_MAX = 16,
    DESK_CTL_SITE_NAME_MIN = 3,
    DESK_CTL_SITE_NAME_MAX = 32,
    DESK_CTL_REASON_MAX = 60,
    DESK_CTL_GUEST_KEY_MAX = 31,
    DESK_CTL_SPOOL_LIST_CAP = 32,
    DESK_CTL_IGNORED_CAP = 32,
    DESK_CTL_STATUS_MIN_INTERVAL_MS = 1000,
    DESK_CTL_STATUS_HEARTBEAT_MS = 2000,
    DESK_CTL_STATUS_MAX_AGE_DEFAULT_S = 10,
    DESK_CTL_STATUS_MAX_AGE_LIMIT_S = 86400,
    DESK_CTL_POLL_INTERVAL_MS = 1000,
    DESK_CTL_MODE_SERVE = 1,
    DESK_CTL_MODE_STATUS = 2,
    DESK_CTL_MODE_CLEAR = 3,
    DESK_CTL_MODE_REST = 4,
    DESK_CTL_MODE_ENABLE = 5,
    DESK_CTL_MODE_DISABLE = 6,
    DESK_CTL_MODE_GUEST_ARGS = 7,
    DESK_CTL_MODE_LOOK = 8,
    DESK_CTL_MODE_NOLOOK = 9,
    DESK_CTL_REQ_CLEAR = 1,
    DESK_CTL_REQ_REST = 2,
    DESK_CTL_REQ_ENABLE = 3,
    DESK_CTL_REQ_DISABLE = 4,
    DESK_CTL_REQ_LOOK = 5,
    DESK_CTL_REQ_NOLOOK = 6,
    DESK_CTL_REST_MIN_MINUTES = 1,
    DESK_CTL_REST_MAX_MINUTES = WORK_REST_CAP_MINUTES,
    DESK_CTL_NONCE_BYTES = 8,
    DESK_CTL_REQ_NAME_MAX = 64,
    DESK_CTL_READBACK_FILE_MAX = 4096,
    DESK_CTL_CROP_BLOBS_MAX = 192,
    DESK_CTL_U64_DIGITS_MAX = sizeof "18446744073709551615" - 1,
    DESK_CTL_HASH_SIGNS = WORK_HASH_BYTES * CORE_HEX_SIGNS_OF_BYTE,
    DESK_CTL_FULL_PATH_BYTES = 324
};

enum {
    DESK_CTL_FILE_WRITE_BY_GROUP_OR_OTHERS = 0022,
    DESK_CTL_FILE_RIGHTS = 0777,
    DESK_CTL_FILE_OWNER_ONLY = 0600,
    DESK_CTL_DIR_OWNER_ONLY = 0700
};

typedef enum desk_ctl_stat_rc {
    DESK_CTL_STAT_MISSING = 0,
    DESK_CTL_STAT_REGULAR,
    DESK_CTL_STAT_DIR,
    DESK_CTL_STAT_SYMLINK,
    DESK_CTL_STAT_NOT_REGULAR,
    DESK_CTL_STAT_PERM,
    DESK_CTL_STAT_IO,
    DESK_CTL_STAT_SOCKET
} desk_ctl_stat_rc;

typedef struct desk_ctl_stat_info {
    uint32_t owner_uid;
    uint32_t mode;
    int64_t mtime_sec;
    uint32_t mtime_nsec;
    uint32_t reserved;
    uint64_t size;
} desk_ctl_stat_info;

typedef struct desk_ctl_stat_ops {
    desk_ctl_stat_rc (*probe)(void *context, const char *path, desk_ctl_stat_info *out_info);
} desk_ctl_stat_ops;

typedef struct desk_ctl_stat_port {
    const desk_ctl_stat_ops *ops;
    void *context;
} desk_ctl_stat_port;

typedef struct desk_ctl_site_map {
    uint16_t site_id;
    uint8_t name_len;
    uint8_t used;
    char name[DESK_CTL_SITE_NAME_MAX + 1u];
    uint8_t reserved[3];
} desk_ctl_site_map;

typedef struct desk_ctl_class_spec {
    uint8_t playbook_hash[WORK_HASH_BYTES];
    uint16_t step_count;
    uint8_t classes[WORK_STEPS_MAX];
    uint8_t used;
    uint8_t reserved[5];
} desk_ctl_class_spec;

typedef struct desk_ctl_parse_err {
    uint32_t line;
    char key[DESK_CTL_GUEST_KEY_MAX + 1u];
    char reason[DESK_CTL_REASON_MAX];
} desk_ctl_parse_err;

typedef struct desk_ctl_crop_blob {
    uint8_t hash[WORK_HASH_BYTES];
    uint32_t length;
} desk_ctl_crop_blob;

typedef struct desk_ctl_crop_blobs {
    uint32_t count;
    desk_ctl_crop_blob blobs[DESK_CTL_CROP_BLOBS_MAX];
} desk_ctl_crop_blobs;

typedef struct desk_ctl_parsed {
    uint8_t has_hours;
    uint8_t has_rest;
    uint8_t has_retention;
    uint8_t has_verify_timeout;
    uint8_t has_readback_wait;
    uint8_t has_club_cfg;
    uint8_t has_console_cfg;
    uint8_t has_input_caps;
    uint8_t has_input_frame;
    uint8_t has_input_seed;
    uint8_t has_screen_size;
    uint8_t has_playbook_ref;
    uint8_t has_playbook;
    uint8_t has_readback_ref;
    uint8_t has_readback;
    uint8_t has_page_plan_ref;
    uint8_t has_page_site_ref;
    uint8_t has_guest_media_dir;
    uint8_t guest_media_dir_len;
    uint8_t reserved_pad;
    char guest_media_dir[WORK_MEDIA_DIR_MAX + 1u];
    guest_cfg guest;
    uint32_t site_count;
    uint32_t landmark_count;
    uint32_t class_count;
    uint32_t verify_timeout_ticks;
    uint32_t readback_wait_ticks;
    uint64_t input_seed;
    work_site_hours_set hours;
    work_site_rest_set rest;
    work_retention_set retention;
    guest_console_settings_set console_cfg;
    guest_input_caps_set input_caps;
    guest_input_frame_set input_frame;
    guest_screen_size_set screen_size;
    work_club_config_set club_cfg_hdr;
    char club_host[WORK_CLUB_HOST_MAX + 1u];
    char club_path[WORK_CLUB_PATH_MAX + 1u];
    char club_secret[WORK_CLUB_SECRET_MAX + 1u];
    char playbook_file[PORTS_KFS_NAME_MAX + 1u];
    uint8_t playbook_file_len;
    uint8_t playbook_expected_hash[WORK_HASH_BYTES];
    char readback_file[PORTS_KFS_NAME_MAX + 1u];
    uint8_t readback_file_len;
    uint8_t readback_expected_hash[WORK_HASH_BYTES];
    uint8_t ref_pad[6];
    char page_plan_file[PORTS_KFS_NAME_MAX + 1u];
    uint8_t page_plan_file_len;
    uint8_t page_plan_expected_hash[WORK_HASH_BYTES];
    char page_site_file[PORTS_KFS_NAME_MAX + 1u];
    uint8_t page_site_file_len;
    uint8_t page_site_expected_hash[WORK_HASH_BYTES];
    work_playbook_loaded playbook_hdr;
    work_step playbook_steps[WORK_STEPS_MAX];
    uint8_t playbook_mods[WORK_STEPS_MAX];
    work_screen_checks_loaded screen_checks_hdr;
    work_screen_check screen_checks[WORK_SCREEN_CHECKS_MAX];
    work_control_checks_loaded control_checks_hdr;
    work_control_check control_checks[WORK_CONTROL_CHECKS_MAX];
    desk_ctl_crop_blobs crop_blobs;
    work_readback_loaded readback_hdr;
    work_step readback_steps[WORK_READBACK_STEPS_MAX];
    desk_ctl_site_map sites[DESK_CTL_SITES_MAX];
    guest_console_landmark_set landmarks[DESK_CTL_LANDMARKS_MAX];
    desk_ctl_class_spec classes[DESK_CTL_CLASSES_MAX];
} desk_ctl_parsed;

typedef struct desk_ctl_span {
    const char *ptr;
    size_t len;
} desk_ctl_span;

typedef struct desk_pb_input {
    core_str_t text;
    const uint8_t *expected_hash;
    playbook_t *scratch;
} desk_pb_input;

__attribute__((warn_unused_result)) bool desk_ctl_site_name_ok(core_str_t name);
__attribute__((warn_unused_result)) bool desk_ctl_kfs_name_ok(core_str_t name);
__attribute__((warn_unused_result)) bool desk_ctl_parse_u64_span(desk_ctl_span span, uint64_t *out_val);
__attribute__((warn_unused_result)) bool desk_ctl_parse_u32_span(desk_ctl_span span, uint32_t *out_val);
__attribute__((warn_unused_result)) bool desk_ctl_parse_i64_span(desk_ctl_span span, int64_t *out_val);
__attribute__((warn_unused_result)) bool desk_ctl_parse_hex_bytes(desk_ctl_span span, uint8_t *out_bytes, size_t byte_len);
void desk_ctl_hex_lower(const uint8_t *src, size_t byte_len, char *dst);
__attribute__((warn_unused_result)) bool desk_ctl_take_token(desk_ctl_span *rest, desk_ctl_span *out_tok);
void desk_ctl_set_err(desk_ctl_parse_err *err, uint32_t line, const char *reason);
void desk_ctl_copy_reason(char dst[DESK_CTL_REASON_MAX], const char *src);
__attribute__((warn_unused_result)) uint32_t desk_ctl_u32_from_size(size_t value);
__attribute__((warn_unused_result)) uint16_t desk_ctl_u16_from_u32(uint32_t value);
__attribute__((warn_unused_result)) uint8_t desk_ctl_u8_from_u32(uint32_t value);
__attribute__((warn_unused_result)) bool desk_ctl_file_owner_mode_ok(const desk_ctl_stat_info *info, uint32_t owner_uid);
__attribute__((warn_unused_result)) bool desk_ctl_dir_owner_mode_ok(const desk_ctl_stat_info *info, uint32_t owner_uid);
__attribute__((warn_unused_result)) bool desk_ctl_join_path(core_str_t dir, core_str_t name, char out[DESK_CTL_FULL_PATH_BYTES]);

__attribute__((warn_unused_result)) bool desk_pb_convert_file(const desk_pb_input *input, desk_ctl_parsed *out, desk_ctl_parse_err *err);
__attribute__((warn_unused_result)) bool desk_pb_fill_screen_checks(const playbook_t *book, const uint8_t playbook_hash[WORK_HASH_BYTES],
                                                                    desk_ctl_parsed *out, desk_ctl_parse_err *err);
__attribute__((warn_unused_result)) bool desk_pb_fill_control_checks(const playbook_t *book, const uint8_t playbook_hash[WORK_HASH_BYTES],
                                                                     desk_ctl_parsed *out, desk_ctl_parse_err *err);
__attribute__((warn_unused_result)) bool desk_pb_fill_crop_blobs(const playbook_t *book, core_str_t text,
                                                                 desk_ctl_crop_blobs *out, desk_ctl_parse_err *err);
__attribute__((warn_unused_result)) bool desk_pb_parse_readback_file(core_str_t text, const uint8_t expected_hash[WORK_HASH_BYTES],
                                                                     desk_ctl_parsed *out, desk_ctl_parse_err *err);
__attribute__((warn_unused_result)) bool desk_ctl_parse_settings(core_str_t text, core_str_t verifier_secret,
                                                                 desk_ctl_parsed *out, desk_ctl_parse_err *err);

#endif
