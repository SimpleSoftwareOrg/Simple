#ifndef APPS_DESK_CTL_STATUS_DESK_CTL_STATUS_H
#define APPS_DESK_CTL_STATUS_DESK_CTL_STATUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "systems/desk/work/club_calls/club_calls.h"
#include "systems/desk/work/run/run.h"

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

void desk_ctl_status_put_kv(core_buf_t *out, const char *key, const char *val);
void desk_ctl_status_put_u64(core_buf_t *out, const char *key, uint64_t val);
void desk_st_put_i64(core_buf_t *out, const char *key, int64_t val);
__attribute__((warn_unused_result)) const char *desk_st_lock_reason_name(uint8_t reason);
__attribute__((warn_unused_result)) const char *desk_ctl_status_stop_reason_name(uint8_t reason);
__attribute__((warn_unused_result)) const char *desk_st_claim_outcome_name(uint8_t code);
__attribute__((warn_unused_result)) const char *desk_st_club_stop_name(uint8_t code);
__attribute__((warn_unused_result)) const char *desk_st_report_outcome_name(uint8_t code);
void desk_st_put_job(core_buf_t *out, const club_calls_state *club, const run_state *run);
void desk_st_put_site_u64(core_buf_t *out, core_str_t name, const char *field, uint64_t val);
void desk_st_put_site_str(core_buf_t *out, core_str_t name, const char *field, const char *val);
__attribute__((warn_unused_result)) bool desk_ctl_eval_status_text(core_str_t text, int64_t now_utc_s, uint32_t max_age_s,
                                                                   core_buf_t *out_msg);
__attribute__((warn_unused_result)) bool desk_ctl_parse_net_counter(core_str_t text, uint64_t *out_packets, uint64_t *out_bytes);
void desk_ctl_put_net_status(const desk_ctl_net_input *input, core_buf_t *out);

#endif
