#ifndef APPS_DESK_CTL_DESK_CTL_H
#define APPS_DESK_CTL_DESK_CTL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/desk/app/desk_app.h"
#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"
#include "systems/desk/work/evidence/evidence.h"
#include "systems/desk/work/site_rest/site_rest.h"

typedef struct desk_ctl_clear_req {
    uint32_t version;
    uint8_t kind;
    uint8_t site_len;
    uint8_t reserved[2];
    uint32_t minutes;
    char site_name[DESK_CTL_SITE_NAME_MAX + 1u];
    int64_t req_time_us;
    uint8_t nonce[DESK_CTL_NONCE_BYTES];
} desk_ctl_clear_req;

typedef struct desk_ctl_request_spec {
    core_str_t site_name;
    uint32_t minutes;
    uint8_t kind;
    uint8_t reserved[3];
} desk_ctl_request_spec;

typedef struct desk_ctl_ignored_entry {
    uint8_t used;
    uint8_t name_len;
    uint8_t reserved[2];
    uint32_t mtime_nsec;
    int64_t mtime_sec;
    char name[PORTS_KFS_NAME_MAX + 1u];
} desk_ctl_ignored_entry;

typedef struct desk_ctl_spool_ctx {
    core_str_t file_name;
    const desk_ctl_clear_req *req;
    uint32_t owner_uid;
} desk_ctl_spool_ctx;

typedef struct desk_ctl_pending_clear {
    uint8_t active;
    uint8_t name_len;
    uint8_t refused_seen;
    uint8_t kind;
    uint8_t enabled;
    uint8_t reserved[3];
    uint32_t person_id;
    int64_t req_time_us;
    int64_t rest_until_us;
    uint8_t site_key[WORK_HASH_BYTES];
    char file_name[PORTS_KFS_NAME_MAX + 1u];
    char site_name[DESK_CTL_SITE_NAME_MAX + 1u];
} desk_ctl_pending_clear;

enum {
    DESK_CTL_REFUSAL_RING_CAP = 256
};

typedef struct desk_ctl_status_obs {
    uint64_t input_since_lock;
    uint64_t capture_since_lock;
    int64_t last_claim_utc;
    int64_t last_report_utc;
    uint8_t last_claim_outcome;
    uint8_t last_report_outcome;
    uint8_t was_locked;
    uint8_t reserved[1];
    uint32_t refusal_head;
    uint32_t refusal_count;
    uint8_t reserved_pad[4];
    int64_t refusal_times_us[DESK_CTL_REFUSAL_RING_CAP];
} desk_ctl_status_obs;

typedef struct desk_ctl_state {
    ports_kfs_t settings_files;
    ports_kfs_t status_files;
    ports_kfs_t spool_files;
    desk_ctl_stat_port stat_port;
    ports_clock_t mono;
    ports_wall_t wall;
    uint32_t owner_uid;
    uint8_t has_settings;
    uint8_t has_status;
    uint8_t has_spool;
    uint8_t settings_loaded;
    uint8_t settings_dirty_apply;
    uint8_t settings_hash_seen;
    uint8_t status_written;
    uint8_t status_dirty;
    uint8_t last_settings_hash[32];
    uint32_t poll_started;
    uint32_t poll_pad;
    uint64_t last_poll_ms;
    uint64_t last_status_ms;
    uint64_t status_writes;
    uint64_t settings_errors;
    uint32_t settings_error_line;
    char settings_error_reason[DESK_CTL_REASON_MAX];
    uint64_t spool_ignored;
    char last_clear_site[DESK_CTL_SITE_NAME_MAX + 1u];
    char last_clear_outcome[16];
    char last_clear_reason[DESK_CTL_REASON_MAX];
    char last_control_site[DESK_CTL_SITE_NAME_MAX + 1u];
    char last_control_command[16];
    char last_control_outcome[16];
    char last_control_reason[DESK_CTL_REASON_MAX];
    uint8_t last_status_hash[32];
    char settings_full_path[256];
    char settings_dir_path[256];
    char settings_file_name[PORTS_KFS_NAME_MAX + 1u];
    char status_file_name[PORTS_KFS_NAME_MAX + 1u];
    char spool_dir_path[256];
    char verifier_secret_name[DESK_APP_SECRET_NAME_MAX + 1u];
    uint8_t verifier_secret_len;
    uint8_t file_pad[7];
    desk_ctl_status_obs obs;
    desk_ctl_pending_clear pending_clear;
    desk_ctl_ignored_entry ignored[DESK_CTL_IGNORED_CAP];
    desk_ctl_parsed active_settings;
    desk_ctl_parsed stage_settings;
    playbook_t playbook_scratch;
    unsigned char file_buf[DESK_CTL_SETTINGS_FILE_MAX + 1u];
    unsigned char pack_buf[8192];
    char path_scratch[324];
    char status_buf[DESK_CTL_STATUS_BUF_MAX];
    char status_cmp_buf[DESK_CTL_STATUS_BUF_MAX];
    char status_site_buf[1024];
    ports_kfs_dirent_t spool_list[DESK_CTL_SPOOL_LIST_CAP];
    site_rest_item_info open_items[SITE_REST_MAX_ITEMS];
    evidence_item ev_items[64];
} desk_ctl_state;

typedef struct desk_ctl_status_io {
    char raw[DESK_CTL_STATUS_BUF_MAX];
    char out[DESK_CTL_STATUS_BUF_MAX + 128u];
    size_t out_len;
} desk_ctl_status_io;

enum {
    DESK_CTL_NET_COUNTER_MAX = 64
};

typedef struct desk_ctl_net_input {
    ports_kfs_t files;
    desk_ctl_stat_port stat_port;
    core_str_t file_name;
    core_str_t full_path;
    int64_t now_utc_s;
} desk_ctl_net_input;

bool desk_ctl_apply_next_setting(desk_app *app, desk_ctl_state *ctl);
bool desk_ctl_settings_load(desk_app *app, desk_ctl_state *ctl, bool force);

bool desk_ctl_parse_request(core_str_t text, desk_ctl_clear_req *out, desk_ctl_parse_err *err);
bool desk_ctl_format_request(const desk_ctl_clear_req *req, core_buf_t *out);
bool desk_ctl_write_request(ports_kfs_t spool_files, ports_wall_t wall, ports_random_t random,
                            const desk_ctl_request_spec *spec);
bool desk_ctl_parse_clear_req(core_str_t text, desk_ctl_clear_req *out, desk_ctl_parse_err *err);
bool desk_ctl_format_clear_req(const desk_ctl_clear_req *req, core_buf_t *out);
bool desk_ctl_write_clear_req(ports_kfs_t spool_files, ports_wall_t wall, ports_random_t random,
                              core_str_t site_name);
void desk_ctl_process_spool(desk_app *app, desk_ctl_state *ctl);
void desk_ctl_finish_spool(desk_app *app, desk_ctl_state *ctl);
void desk_ctl_spool_finish_pending(desk_app *app, desk_ctl_state *ctl);
void desk_ctl_spool_handle(desk_app *app, desk_ctl_state *ctl, const desk_ctl_spool_ctx *ctx);

bool desk_ctl_render_status(const desk_app *app, desk_ctl_state *ctl,
                            int64_t now_utc_s, core_buf_t *out);
void desk_ctl_status_put_kv(core_buf_t *out, const char *key, const char *val);
void desk_ctl_status_put_u64(core_buf_t *out, const char *key, uint64_t val);
const char *desk_ctl_status_stop_reason_name(uint8_t reason);
void desk_ctl_status_note_refusal(desk_ctl_status_obs *obs, int64_t time_us);
bool desk_ctl_status_refusals_7d(const desk_ctl_status_obs *obs, int64_t now_utc_s,
                                 uint64_t *out_count);
void desk_ctl_status_put_facts(const evidence_state *evi, const desk_ctl_state *ctl,
                               int64_t now_utc_s, core_buf_t *out);
bool desk_ctl_maybe_write_status(const desk_app *app, desk_ctl_state *ctl, bool force);
bool desk_ctl_eval_status_text(core_str_t text, int64_t now_utc_s, uint32_t max_age_s,
                               core_buf_t *out_msg);
bool desk_ctl_parse_net_counter(core_str_t text, uint64_t *out_packets, uint64_t *out_bytes);
void desk_ctl_put_net_status(const desk_ctl_net_input *input, core_buf_t *out);

void desk_ctl_observe(void *context, const evhost_delivery *delivery);
void desk_ctl_init(desk_ctl_state *ctl, desk_app *app);
void desk_ctl_before_turn(desk_app *app, desk_ctl_state *ctl);
void desk_ctl_after_turn(desk_app *app, desk_ctl_state *ctl);

#endif
