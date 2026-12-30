#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg_internal.h"

enum { LANDMARK_SITE = 0, LANDMARK_BOOK_HASH = 1, LANDMARK_CODE = 2 };
enum { CAPS_ACTIONS_A_RUN = 0, CAPS_RUNS_A_DAY = 1, CAPS_SUBMITS_A_SITE_AND_DAY = 2 };

static bool desk_cfg_landmark_dup(const desk_ctl_parsed *out, uint16_t site_id) {
    for (uint32_t idx = 0u; idx < out->landmark_count; idx++) {
        if (out->landmarks[idx].site_id == site_id) return true;
    }
    return false;
}

static bool desk_cfg_hash_named(const uint8_t hash[EV_BLOB_HASH_BYTES]) {
    for (uint32_t idx = 0u; idx < EV_BLOB_HASH_BYTES; idx++) {
        if (hash[idx] != 0u) return true;
    }
    return false;
}

static bool desk_cfg_take_triple_toks(desk_ctl_span rest, desk_ctl_span toks[DESK_CFG_TRIPLE]) {
    for (uint32_t idx = 0u; idx < DESK_CFG_TRIPLE; idx++) {
        if (!desk_ctl_take_token(&rest, &toks[idx])) return false;
    }
    return rest.len == 0u;
}

static bool desk_cfg_parse_landmark(desk_ctl_span rest, const desk_ctl_parsed *out,
                                    guest_console_landmark_set *slot) {
    desk_ctl_span toks[DESK_CFG_TRIPLE];
    uint32_t site_raw = 0u;
    uint32_t code = 0u;
    if (!desk_cfg_take_triple_toks(rest, toks)) return false;
    if (!desk_ctl_parse_u32_span(toks[LANDMARK_SITE], &site_raw) || site_raw == 0u || site_raw > UINT16_MAX) {
        return false;
    }
    if (desk_cfg_landmark_dup(out, desk_ctl_u16_from_u32(site_raw))) return false;
    if (!desk_ctl_parse_hex_bytes(toks[LANDMARK_BOOK_HASH], slot->playbook_hash, EV_BLOB_HASH_BYTES)) return false;
    if (!desk_cfg_hash_named(slot->playbook_hash)) return false;
    if (!desk_ctl_parse_u32_span(toks[LANDMARK_CODE], &code)) return false;
    slot->site_id = desk_ctl_u16_from_u32(site_raw);
    slot->landmark_code = code;
    return true;
}

static bool desk_cfg_on_landmark(desk_ctl_span rest, desk_cfg_ctx *ctx) {
    guest_console_landmark_set *slot;
    if (ctx->out->landmark_count >= DESK_CTL_LANDMARKS_MAX) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "too_many_landmarks");
        return false;
    }
    slot = &ctx->out->landmarks[ctx->out->landmark_count];
    memset(slot, 0, sizeof *slot);
    if (!desk_cfg_parse_landmark(rest, ctx->out, slot)) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_console_landmark");
        return false;
    }
    ctx->out->landmark_count++;
    return true;
}

static bool desk_cfg_on_caps(desk_ctl_span rest, desk_cfg_ctx *ctx) {
    uint32_t vals[DESK_CFG_TRIPLE] = {0u, 0u, 0u};
    if (ctx->out->has_input_caps != 0u) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "dup_input_caps");
        return false;
    }
    if (!desk_cfg_take_u32_triple(rest, vals)) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_input_caps");
        return false;
    }
    ctx->out->input_caps.actions_per_run = vals[CAPS_ACTIONS_A_RUN];
    ctx->out->input_caps.runs_per_day = vals[CAPS_RUNS_A_DAY];
    ctx->out->input_caps.submits_per_site_per_day = vals[CAPS_SUBMITS_A_SITE_AND_DAY];
    ctx->out->has_input_caps = 1u;
    return true;
}

static bool desk_cfg_on_dim(desk_ctl_span rest, uint8_t *flag, uint32_t *out_w, uint32_t *out_h) {
    uint32_t vals[2] = {0u, 0u};
    if (*flag != 0u || !desk_cfg_on_pair(rest, vals)) return false;
    if (vals[0] == 0u || vals[0] > GUEST_FRAME_DIM_MAX || vals[1] == 0u || vals[1] > GUEST_FRAME_DIM_MAX) {
        return false;
    }
    *out_w = vals[0];
    *out_h = vals[1];
    *flag = 1u;
    return true;
}

static bool desk_cfg_on_console_settings(desk_ctl_span rest, desk_cfg_ctx *ctx) {
    uint32_t vals[2] = {0u, 0u};
    if (ctx->out->has_console_cfg != 0u || !desk_cfg_on_pair(rest, vals) ||
        vals[0] < GUEST_CONSOLE_PROBE_LIMIT_MIN || vals[0] > GUEST_CONSOLE_PROBE_LIMIT_MAX ||
        vals[1] > GUEST_CONSOLE_REST_MAX) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_console_settings");
        return false;
    }
    ctx->out->console_cfg.probe_limit_ticks = vals[0];
    ctx->out->console_cfg.rest_ticks = vals[1];
    ctx->out->has_console_cfg = 1u;
    return true;
}

static bool desk_cfg_on_frame_or_size(desk_ctl_span key, desk_ctl_span rest, desk_cfg_ctx *ctx) {
    if (desk_cfg_key_eq(key, "input_frame")) {
        if (desk_cfg_on_dim(rest, &ctx->out->has_input_frame,
                            &ctx->out->input_frame.width, &ctx->out->input_frame.height)) return true;
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_input_frame");
        return false;
    }
    if (desk_cfg_on_dim(rest, &ctx->out->has_screen_size,
                        &ctx->out->screen_size.width, &ctx->out->screen_size.height)) return true;
    desk_ctl_set_err(ctx->err, ctx->line_num, "bad_screen_size");
    return false;
}

static bool desk_cfg_on_guest(desk_ctl_span key, desk_ctl_span rest, desk_cfg_ctx *ctx) {
    desk_ctl_span tok;
    const char *reason = "bad_value";
    if (desk_ctl_take_token(&rest, &tok) && rest.len == 0u) {
        reason = guest_cfg_take(&ctx->out->guest, (core_str_t){key.ptr, key.len},
                                (core_str_t){tok.ptr, tok.len});
    }
    if (reason != NULL) desk_cfg_set_key_err(ctx->err, ctx->line_num, key, reason);
    return reason == NULL;
}

bool desk_cfg_on_console_and_guest(desk_ctl_span key, desk_ctl_span rest, desk_cfg_ctx *ctx) {
    if (desk_cfg_key_eq(key, "console_settings")) return desk_cfg_on_console_settings(rest, ctx);
    if (desk_cfg_key_eq(key, "console_landmark")) return desk_cfg_on_landmark(rest, ctx);
    if (desk_cfg_key_eq(key, "input_caps")) return desk_cfg_on_caps(rest, ctx);
    if (desk_cfg_key_eq(key, "input_frame") || desk_cfg_key_eq(key, "screen_size")) {
        return desk_cfg_on_frame_or_size(key, rest, ctx);
    }
    if (guest_cfg_key_known((core_str_t){key.ptr, key.len})) return desk_cfg_on_guest(key, rest, ctx);
    desk_ctl_set_err(ctx->err, ctx->line_num, "unknown_setting");
    return false;
}

static bool desk_cfg_on_verify_timeout(desk_ctl_span val_tok, desk_cfg_ctx *ctx) {
    uint32_t num = 0u;
    if (ctx->out->has_verify_timeout != 0u || !desk_ctl_parse_u32_span(val_tok, &num) ||
        num < WORK_VERIFY_TIMEOUT_MIN_TICKS || num > WORK_VERIFY_TIMEOUT_MAX_TICKS) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_verify_timeout");
        return false;
    }
    ctx->out->verify_timeout_ticks = num;
    ctx->out->has_verify_timeout = 1u;
    return true;
}

static bool desk_cfg_on_readback_wait(desk_ctl_span val_tok, desk_cfg_ctx *ctx) {
    uint32_t num = 0u;
    if (ctx->out->has_readback_wait != 0u || !desk_ctl_parse_u32_span(val_tok, &num) ||
        num < WORK_READBACK_WAIT_MIN_TICKS || num > WORK_READBACK_WAIT_MAX_TICKS) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_readback_wait");
        return false;
    }
    ctx->out->readback_wait_ticks = num;
    ctx->out->has_readback_wait = 1u;
    return true;
}

bool desk_cfg_on_scalar(desk_ctl_span key, desk_ctl_span rest, desk_cfg_ctx *ctx) {
    desk_ctl_span val_tok;
    if (!desk_ctl_take_token(&rest, &val_tok) || rest.len != 0u) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_scalar_syntax");
        return false;
    }
    if (desk_cfg_key_eq(key, "verify_timeout")) return desk_cfg_on_verify_timeout(val_tok, ctx);
    if (desk_cfg_key_eq(key, "readback_wait")) return desk_cfg_on_readback_wait(val_tok, ctx);
    if (ctx->out->has_input_seed != 0u || !desk_ctl_parse_u64_span(val_tok, &ctx->out->input_seed)) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_input_seed");
        return false;
    }
    ctx->out->has_input_seed = 1u;
    return true;
}
