#ifndef APPS_DESK_CTL_CFG_DESK_CTL_CFG_INTERNAL_H
#define APPS_DESK_CTL_CFG_DESK_CTL_CFG_INTERNAL_H

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"

enum { DESK_CFG_TRIPLE = 3 };

typedef struct desk_cfg_ctx {
    core_str_t verifier_secret;
    desk_ctl_parsed *out;
    desk_ctl_parse_err *err;
    uint32_t line_num;
    uint32_t reserved;
} desk_cfg_ctx;

__attribute__((warn_unused_result)) bool desk_cfg_key_eq(desk_ctl_span tok, const char *lit);
void desk_cfg_set_key_err(desk_ctl_parse_err *err, uint32_t line, desk_ctl_span key, const char *reason);
__attribute__((warn_unused_result)) bool desk_cfg_take_u32_triple(desk_ctl_span rest, uint32_t vals[DESK_CFG_TRIPLE]);
__attribute__((warn_unused_result)) bool desk_cfg_on_pair(desk_ctl_span rest, uint32_t out_vals[2]);
__attribute__((warn_unused_result)) bool desk_cfg_on_console_and_guest(desk_ctl_span key, desk_ctl_span rest, desk_cfg_ctx *ctx);
__attribute__((warn_unused_result)) bool desk_pb_step_screen_index(const playbook_t *book, const playbook_step_t *step, uint8_t *out_index);
__attribute__((warn_unused_result)) bool desk_pb_landmark_is_checked(const playbook_t *book, const desk_ctl_parsed *out, desk_ctl_parse_err *err);
__attribute__((warn_unused_result)) bool desk_cfg_on_scalar(desk_ctl_span key, desk_ctl_span rest, desk_cfg_ctx *ctx);

#endif
