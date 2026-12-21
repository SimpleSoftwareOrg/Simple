#ifndef APPS_DESK_CTL_CFG_DESK_CTL_CFG_INTERNAL_H
#define APPS_DESK_CTL_CFG_DESK_CTL_CFG_INTERNAL_H

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"

typedef struct desk_cfg_ctx {
    core_str_t verifier_secret;
    desk_ctl_parsed *out;
    desk_ctl_parse_err *err;
    uint32_t line_num;
    uint32_t reserved;
} desk_cfg_ctx;

bool desk_cfg_key_eq(desk_ctl_span tok, const char *lit);
void desk_cfg_set_key_err(desk_ctl_parse_err *err, uint32_t line, desk_ctl_span key, const char *reason);
bool desk_cfg_guest_key(desk_ctl_span key);
bool desk_cfg_on_guest_const(desk_ctl_span key, desk_ctl_span rest, desk_cfg_ctx *ctx);
bool desk_cfg_take_u32_triple(desk_ctl_span rest, uint32_t vals[3]);
bool desk_cfg_on_pair(desk_ctl_span rest, uint32_t out_vals[2]);
bool desk_cfg_on_console_and_guest(desk_ctl_span key, desk_ctl_span rest, desk_cfg_ctx *ctx);
bool desk_cfg_on_scalar(desk_ctl_span key, desk_ctl_span rest, desk_cfg_ctx *ctx);

#endif
