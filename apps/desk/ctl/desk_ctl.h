#ifndef APPS_DESK_CTL_DESK_CTL_H
#define APPS_DESK_CTL_DESK_CTL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/desk/app/desk_app.h"
#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"
#include "apps/desk/ctl_spool/desk_ctl_spool.h"
#include "apps/desk/ctl_status/desk_ctl_status.h"
#include "systems/desk/work/evidence/evidence.h"
#include "systems/desk/work/site_rest/site_rest.h"

typedef struct desk_ctl_status_io {
    char raw[DESK_CTL_STATUS_BUF_MAX];
    char out[DESK_CTL_STATUS_BUF_MAX + 128u];
    size_t out_len;
} desk_ctl_status_io;

typedef struct desk_cfg_read_req {
    core_str_t file_name;
    size_t max_bytes;
} desk_cfg_read_req;

__attribute__((warn_unused_result)) bool desk_ctl_apply_next_setting(desk_app *app, desk_ctl_state *ctl);
__attribute__((warn_unused_result)) bool desk_ctl_settings_load(desk_app *app, desk_ctl_state *ctl, bool force);
void desk_ctl_settings_record_error(desk_ctl_state *ctl, const desk_ctl_parse_err *err);
__attribute__((warn_unused_result)) bool desk_ctl_playbook_crops_ok(desk_app *app, desk_ctl_state *ctl, desk_ctl_parse_err *err);
__attribute__((warn_unused_result)) bool desk_ctl_playbook_checks_sync(desk_app *app, desk_ctl_state *ctl, bool *emitted);
__attribute__((warn_unused_result)) bool desk_ctl_control_checks_sync(desk_app *app, desk_ctl_state *ctl, bool *emitted);
__attribute__((warn_unused_result)) bool desk_cfg_read_checked(desk_ctl_state *ctl, const desk_cfg_read_req *req, size_t *out_len, desk_ctl_parse_err *err);
__attribute__((warn_unused_result)) bool desk_ctl_pages_load(desk_ctl_state *ctl, desk_ctl_parse_err *err);
__attribute__((warn_unused_result)) bool desk_ctl_pages_apply(desk_app *app, desk_ctl_state *ctl, bool *emitted);
__attribute__((warn_unused_result)) bool desk_ctl_landmarks_known(const desk_app *app, const desk_ctl_parsed *cfg, desk_ctl_parse_err *err);
void desk_ctl_landmarks_take_back(desk_app *app, const desk_ctl_state *ctl);
__attribute__((warn_unused_result)) const char *desk_ctl_landmark_way(const desk_app *app);
__attribute__((warn_unused_result)) bool desk_ctl_books_apply(desk_app *app, desk_ctl_state *ctl, bool *emitted);

__attribute__((warn_unused_result)) bool desk_ctl_render_status(const desk_app *app, desk_ctl_state *ctl,
                                                                int64_t now_utc_s, core_buf_t *out);
void desk_ctl_status_note_refusal(desk_ctl_status_obs *obs, int64_t time_us);
__attribute__((warn_unused_result)) bool desk_ctl_status_refusals_7d(const desk_ctl_status_obs *obs, int64_t now_utc_s,
                                                                     uint64_t *out_count);
void desk_ctl_status_put_facts(const evidence_state *evi, const desk_ctl_state *ctl,
                               int64_t now_utc_s, core_buf_t *out);
__attribute__((warn_unused_result)) bool desk_ctl_maybe_write_status(const desk_app *app, desk_ctl_state *ctl, bool force);

void desk_ctl_observe(void *context, const evhost_delivery *delivery);
void desk_ctl_init(desk_ctl_state *ctl, desk_app *app);
void desk_ctl_before_turn(desk_app *app, desk_ctl_state *ctl);
void desk_ctl_after_turn(desk_app *app, desk_ctl_state *ctl);

#endif
