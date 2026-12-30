#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg_internal.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/url/url.h"

enum { HOURS_ON = 0, HOURS_START = 1, HOURS_END = 2 };
enum { REST_AFTER_WARNING = 0, REST_AFTER_OTHER = 1, REST_BETWEEN_RUNS = 2 };
enum { CLUB_HOST = 0, CLUB_PATH = 1, CLUB_SECRET = 2, CLUB_TEXTS = 3 };
enum { CLUB_RENEW = 0, CLUB_BACKOFF_BASE = 1, CLUB_BACKOFF_MOST = 2, CLUB_BUDGET = 3, CLUB_NUMBERS = 4 };
enum { CLUB_WORDS = CLUB_TEXTS + CLUB_NUMBERS };

bool desk_cfg_key_eq(desk_ctl_span tok, const char *lit) {
    size_t len = strlen(lit);
    return tok.len == len && memcmp(tok.ptr, lit, len) == 0;
}

static bool desk_cfg_site_dup(const desk_ctl_parsed *out, uint16_t site_id, core_str_t name) {
    for (uint32_t idx = 0u; idx < out->site_count; idx++) {
        if (out->sites[idx].site_id == site_id) return true;
        if (out->sites[idx].name_len == name.len &&
            memcmp(out->sites[idx].name, name.ptr, name.len) == 0) {
            return true;
        }
    }
    return false;
}

static bool desk_cfg_store_site(desk_cfg_ctx *ctx, uint16_t site_id, core_str_t name) {
    desk_ctl_site_map *slot;
    if (!desk_ctl_site_name_ok(name) || desk_cfg_site_dup(ctx->out, site_id, name) ||
        ctx->out->site_count >= DESK_CTL_SITES_MAX) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_site_entry");
        return false;
    }
    slot = &ctx->out->sites[ctx->out->site_count];
    slot->site_id = site_id;
    slot->name_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(name.len));
    slot->used = 1u;
    memcpy(slot->name, name.ptr, name.len);
    ctx->out->site_count++;
    return true;
}

static bool desk_cfg_on_site(desk_ctl_span rest, desk_cfg_ctx *ctx) {
    desk_ctl_span id_tok;
    desk_ctl_span name_tok;
    uint32_t raw_id = 0u;
    if (!desk_ctl_take_token(&rest, &id_tok) || !desk_ctl_take_token(&rest, &name_tok) || rest.len != 0u) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_site_syntax");
        return false;
    }
    if (!desk_ctl_parse_u32_span(id_tok, &raw_id) || raw_id == 0u || raw_id > UINT16_MAX) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_site_id");
        return false;
    }
    return desk_cfg_store_site(ctx, desk_ctl_u16_from_u32(raw_id), (core_str_t){name_tok.ptr, name_tok.len});
}

static bool desk_cfg_on_file_ref(desk_ctl_span rest, char dst[PORTS_KFS_NAME_MAX + 1u],
                                 uint8_t *dst_len, uint8_t dst_hash[WORK_HASH_BYTES]) {
    desk_ctl_span file_tok;
    desk_ctl_span hash_tok;
    core_str_t fname;
    if (!desk_ctl_take_token(&rest, &file_tok) || !desk_ctl_take_token(&rest, &hash_tok) || rest.len != 0u) {
        return false;
    }
    fname = (core_str_t){file_tok.ptr, file_tok.len};
    if (!desk_ctl_kfs_name_ok(fname) || !desk_ctl_parse_hex_bytes(hash_tok, dst_hash, WORK_HASH_BYTES)) {
        return false;
    }
    memset(dst, 0, PORTS_KFS_NAME_MAX + 1u);
    memcpy(dst, fname.ptr, fname.len);
    *dst_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(fname.len));
    return true;
}

bool desk_cfg_take_u32_triple(desk_ctl_span rest, uint32_t vals[DESK_CFG_TRIPLE]) {
    desk_ctl_span tok;
    for (uint32_t idx = 0u; idx < DESK_CFG_TRIPLE; idx++) {
        if (!desk_ctl_take_token(&rest, &tok) || !desk_ctl_parse_u32_span(tok, &vals[idx])) return false;
    }
    return rest.len == 0u;
}

static bool desk_cfg_on_hours(desk_ctl_span rest, desk_cfg_ctx *ctx) {
    uint32_t vals[DESK_CFG_TRIPLE] = {0u, 0u, 0u};
    if (ctx->out->has_hours != 0u) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "dup_site_hours");
        return false;
    }
    if (!desk_cfg_take_u32_triple(rest, vals)) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_site_hours");
        return false;
    }
    if (vals[HOURS_ON] > 1u || vals[HOURS_START] > WORK_UTC_MIN_MAX || vals[HOURS_END] > WORK_UTC_MIN_MAX) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "site_hours_range");
        return false;
    }
    ctx->out->hours.enabled = desk_ctl_u8_from_u32(vals[HOURS_ON]);
    ctx->out->hours.start_min_utc = desk_ctl_u16_from_u32(vals[HOURS_START]);
    ctx->out->hours.end_min_utc = desk_ctl_u16_from_u32(vals[HOURS_END]);
    ctx->out->has_hours = 1u;
    return true;
}

static bool desk_cfg_on_rest(desk_ctl_span rest, desk_cfg_ctx *ctx) {
    uint32_t vals[DESK_CFG_TRIPLE] = {0u, 0u, 0u};
    if (ctx->out->has_rest != 0u) { desk_ctl_set_err(ctx->err, ctx->line_num, "dup_site_rest"); return false; }
    if (!desk_cfg_take_u32_triple(rest, vals)) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_site_rest");
        return false;
    }
    if (vals[REST_AFTER_WARNING] < WORK_WARN_REST_MIN_S || vals[REST_AFTER_WARNING] > WORK_WARN_REST_MAX_S ||
        vals[REST_AFTER_OTHER] > WORK_OTHER_REST_MAX_S || vals[REST_BETWEEN_RUNS] > WORK_RUN_GAP_MAX_S) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "site_rest_range");
        return false;
    }
    ctx->out->rest.warning_rest_s = vals[REST_AFTER_WARNING];
    ctx->out->rest.other_rest_s = vals[REST_AFTER_OTHER];
    ctx->out->rest.run_gap_s = vals[REST_BETWEEN_RUNS];
    ctx->out->has_rest = 1u;
    return true;
}

static uint8_t desk_cfg_class_code(desk_ctl_span name) {
    if (desk_cfg_key_eq(name, "keep")) return WORK_RETENTION_KEEP;
    if (desk_cfg_key_eq(name, "short")) return WORK_RETENTION_SHORT;
    return 0u;
}

static bool desk_cfg_next_csv_code(desk_ctl_span csv, size_t *pos, uint8_t *out_code) {
    size_t start = *pos;
    size_t cur = start;
    while (cur < csv.len && csv.ptr[cur] != ',') cur++;
    *out_code = desk_cfg_class_code((desk_ctl_span){csv.ptr + start, cur - start});
    if (*out_code == 0u) return false;
    if (cur < csv.len && cur + 1u == csv.len) return false;
    *pos = cur < csv.len ? cur + 1u : cur;
    return true;
}

static bool desk_cfg_parse_class_csv(desk_ctl_span csv, desk_ctl_class_spec *spec) {
    size_t pos = 0u;
    uint16_t count = 0u;
    if (csv.len == 0u) return false;
    while (pos < csv.len) {
        uint8_t code = 0u;
        if (count >= WORK_STEPS_MAX || !desk_cfg_next_csv_code(csv, &pos, &code)) return false;
        spec->classes[count] = code;
        count++;
    }
    spec->step_count = count;
    return count > 0u;
}

static bool desk_cfg_class_dup(const desk_ctl_parsed *out, const uint8_t hash[WORK_HASH_BYTES]) {
    for (uint32_t idx = 0u; idx < out->class_count; idx++) {
        if (memcmp(out->classes[idx].playbook_hash, hash, WORK_HASH_BYTES) == 0) return true;
    }
    return false;
}

static bool desk_cfg_on_step_classes(desk_ctl_span rest, desk_cfg_ctx *ctx) {
    desk_ctl_span hash_tok;
    desk_ctl_span csv_tok;
    desk_ctl_class_spec *spec;
    if (ctx->out->class_count >= DESK_CTL_CLASSES_MAX) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "too_many_step_classes");
        return false;
    }
    spec = &ctx->out->classes[ctx->out->class_count];
    memset(spec, 0, sizeof *spec);
    if (!desk_ctl_take_token(&rest, &hash_tok) || !desk_ctl_take_token(&rest, &csv_tok) || rest.len != 0u ||
        !desk_ctl_parse_hex_bytes(hash_tok, spec->playbook_hash, WORK_HASH_BYTES) ||
        desk_cfg_class_dup(ctx->out, spec->playbook_hash) || !desk_cfg_parse_class_csv(csv_tok, spec)) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_step_classes");
        return false;
    }
    spec->used = 1u;
    ctx->out->class_count++;
    return true;
}

bool desk_cfg_on_pair(desk_ctl_span rest, uint32_t out_vals[2]) {
    desk_ctl_span first;
    desk_ctl_span second;
    if (!desk_ctl_take_token(&rest, &first) || !desk_ctl_take_token(&rest, &second) || rest.len != 0u) {
        return false;
    }
    return desk_ctl_parse_u32_span(first, &out_vals[0]) && desk_ctl_parse_u32_span(second, &out_vals[1]);
}

static bool desk_cfg_on_retention(desk_ctl_span rest, desk_cfg_ctx *ctx) {
    uint32_t vals[2] = {0u, 0u};
    if (ctx->out->has_retention != 0u || !desk_cfg_on_pair(rest, vals) ||
        vals[0] < WORK_SHORT_SPAN_MIN_S || vals[0] > WORK_SHORT_SPAN_MAX_S ||
        vals[1] < WORK_KEEP_SPAN_MIN_S || vals[1] > WORK_KEEP_SPAN_MAX_S || vals[0] > vals[1]) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_retention");
        return false;
    }
    ctx->out->retention.short_span_s = vals[0];
    ctx->out->retention.keep_span_s = vals[1];
    ctx->out->has_retention = 1u;
    return true;
}

static bool desk_cfg_club_path_ok(core_str_t path) {
    if (path.ptr == NULL || path.len == 0u || path.len > WORK_CLUB_PATH_MAX || path.ptr[0] != '/') {
        return false;
    }
    for (size_t idx = 0u; idx < path.len; idx++) {
        if (http_url_byte_bad((unsigned char)path.ptr[idx])) return false;
    }
    return true;
}

static bool desk_cfg_club_texts_ok(const desk_ctl_span toks[CLUB_TEXTS], core_str_t verifier_secret) {
    core_str_t host = {toks[CLUB_HOST].ptr, toks[CLUB_HOST].len};
    core_str_t path = {toks[CLUB_PATH].ptr, toks[CLUB_PATH].len};
    core_str_t secret = {toks[CLUB_SECRET].ptr, toks[CLUB_SECRET].len};
    if (!http_host_valid(host) || !desk_cfg_club_path_ok(path) || !desk_app_secret_name_ok(secret)) {
        return false;
    }
    return verifier_secret.len != secret.len || verifier_secret.len == 0u ||
           memcmp(verifier_secret.ptr, secret.ptr, secret.len) != 0;
}

static bool desk_cfg_club_store(const desk_ctl_span toks[CLUB_TEXTS], const uint32_t vals[CLUB_NUMBERS],
                                core_str_t verifier_secret, desk_ctl_parsed *out) {
    if (!desk_cfg_club_texts_ok(toks, verifier_secret)) return false;
    if (vals[CLUB_RENEW] > WORK_CLUB_RENEW_MAX_S || vals[CLUB_BACKOFF_BASE] > WORK_CLUB_BACKOFF_BASE_MAX_S ||
        vals[CLUB_BACKOFF_MOST] > WORK_CLUB_BACKOFF_MAX_LIMIT_S || vals[CLUB_BUDGET] > WORK_CLUB_BUDGET_MAX_MS) {
        return false;
    }
    memcpy(out->club_host, toks[CLUB_HOST].ptr, toks[CLUB_HOST].len);
    memcpy(out->club_path, toks[CLUB_PATH].ptr, toks[CLUB_PATH].len);
    memcpy(out->club_secret, toks[CLUB_SECRET].ptr, toks[CLUB_SECRET].len);
    out->club_cfg_hdr = (work_club_config_set){
        .lease_renew_s = vals[CLUB_RENEW], .report_backoff_base_s = vals[CLUB_BACKOFF_BASE],
        .report_backoff_max_s = vals[CLUB_BACKOFF_MOST], .budget_ms = desk_ctl_u16_from_u32(vals[CLUB_BUDGET]),
        .host_bytes = desk_ctl_u16_from_u32(desk_ctl_u32_from_size(toks[CLUB_HOST].len)),
        .path_bytes = desk_ctl_u16_from_u32(desk_ctl_u32_from_size(toks[CLUB_PATH].len)),
        .secret_name_bytes = desk_ctl_u16_from_u32(desk_ctl_u32_from_size(toks[CLUB_SECRET].len)),
    };
    out->has_club_cfg = 1u;
    return true;
}

static bool desk_cfg_read_club_args(desk_ctl_span rest, desk_ctl_span toks[CLUB_WORDS],
                                    uint32_t vals[CLUB_NUMBERS], desk_cfg_ctx *ctx) {
    for (uint32_t idx = 0u; idx < CLUB_WORDS; idx++) {
        if (!desk_ctl_take_token(&rest, &toks[idx])) {
            desk_ctl_set_err(ctx->err, ctx->line_num, "bad_club_config");
            return false;
        }
    }
    for (uint32_t idx = 0u; idx < CLUB_NUMBERS; idx++) {
        if (!desk_ctl_parse_u32_span(toks[CLUB_TEXTS + idx], &vals[idx])) {
            desk_ctl_set_err(ctx->err, ctx->line_num, "bad_club_config_num");
            return false;
        }
    }
    return rest.len == 0u;
}

static bool desk_cfg_on_club(desk_ctl_span rest, desk_cfg_ctx *ctx) {
    desk_ctl_span toks[CLUB_WORDS];
    uint32_t vals[CLUB_NUMBERS] = {0u, 0u, 0u, 0u};
    if (ctx->out->has_club_cfg != 0u) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "dup_club_config");
        return false;
    }
    if (!desk_cfg_read_club_args(rest, toks, vals, ctx)) {
        if (ctx->err != NULL && ctx->err->reason[0] == '\0') {
            desk_ctl_set_err(ctx->err, ctx->line_num, "club_config_range");
        }
        return false;
    }
    if (!desk_cfg_club_store(toks, vals, ctx->verifier_secret, ctx->out)) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "club_config_range");
        return false;
    }
    return true;
}

static bool desk_cfg_on_book_ref(desk_ctl_span key, desk_ctl_span line, desk_cfg_ctx *ctx) {
    if (desk_cfg_key_eq(key, "playbook")) {
        if (ctx->out->has_playbook_ref == 0u &&
            desk_cfg_on_file_ref(line, ctx->out->playbook_file, &ctx->out->playbook_file_len,
                                 ctx->out->playbook_expected_hash)) {
            ctx->out->has_playbook_ref = 1u;
            return true;
        }
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_playbook_ref");
        return false;
    }
    if (ctx->out->has_readback_ref == 0u &&
        desk_cfg_on_file_ref(line, ctx->out->readback_file, &ctx->out->readback_file_len,
                             ctx->out->readback_expected_hash)) {
        ctx->out->has_readback_ref = 1u;
        return true;
    }
    desk_ctl_set_err(ctx->err, ctx->line_num, "bad_readback_ref");
    return false;
}

static bool desk_cfg_on_page_ref(desk_ctl_span key, desk_ctl_span line, desk_cfg_ctx *ctx) {
    desk_ctl_parsed *out = ctx->out;
    if (desk_cfg_key_eq(key, "page_plan")) {
        if (out->has_page_plan_ref == 0u &&
            desk_cfg_on_file_ref(line, out->page_plan_file, &out->page_plan_file_len, out->page_plan_expected_hash)) {
            out->has_page_plan_ref = 1u;
            return true;
        }
    } else if (out->has_page_site_ref == 0u &&
               desk_cfg_on_file_ref(line, out->page_site_file, &out->page_site_file_len, out->page_site_expected_hash)) {
        out->has_page_site_ref = 1u;
        return true;
    }
    desk_ctl_set_err(ctx->err, ctx->line_num, "bad_page_ref");
    return false;
}

static bool desk_cfg_on_site_or_retention(desk_ctl_span key, desk_ctl_span line, desk_cfg_ctx *ctx) {
    if (desk_cfg_key_eq(key, "site")) return desk_cfg_on_site(line, ctx);
    if (desk_cfg_key_eq(key, "site_hours")) return desk_cfg_on_hours(line, ctx);
    if (desk_cfg_key_eq(key, "site_rest")) return desk_cfg_on_rest(line, ctx);
    if (desk_cfg_key_eq(key, "step_classes")) return desk_cfg_on_step_classes(line, ctx);
    if (desk_cfg_key_eq(key, "retention")) return desk_cfg_on_retention(line, ctx);
    return desk_cfg_on_console_and_guest(key, line, ctx);
}

static bool desk_cfg_on_media_dir(desk_ctl_span rest, desk_cfg_ctx *ctx) {
    desk_ctl_span path_tok;
    core_str_t path;
    if (ctx->out->has_guest_media_dir != 0u) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "dup_guest_media_dir"); return false;
    }
    if (!desk_ctl_take_token(&rest, &path_tok) || rest.len != 0u) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_guest_media_dir"); return false;
    }
    path = (core_str_t){path_tok.ptr, path_tok.len};
    if (!cbind_media_dir_ok(path)) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_guest_media_dir"); return false;
    }
    memcpy(ctx->out->guest_media_dir, path.ptr, path.len);
    ctx->out->guest_media_dir_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(path.len));
    ctx->out->has_guest_media_dir = 1u;
    return true;
}

static bool desk_cfg_dispatch_work(desk_ctl_span key, desk_ctl_span line, desk_cfg_ctx *ctx) {
    if (desk_cfg_key_eq(key, "playbook") || desk_cfg_key_eq(key, "readback")) {
        return desk_cfg_on_book_ref(key, line, ctx);
    }
    if (desk_cfg_key_eq(key, "page_plan") || desk_cfg_key_eq(key, "page_site")) return desk_cfg_on_page_ref(key, line, ctx);
    if (desk_cfg_key_eq(key, "club_config")) return desk_cfg_on_club(line, ctx);
    if (desk_cfg_key_eq(key, "guest_media_dir")) return desk_cfg_on_media_dir(line, ctx);
    return desk_cfg_on_site_or_retention(key, line, ctx);
}

static bool desk_cfg_dispatch_line(desk_ctl_span line, desk_cfg_ctx *ctx) {
    desk_ctl_span key;
    if (!desk_ctl_take_token(&line, &key)) {
        desk_ctl_set_err(ctx->err, ctx->line_num, "bad_line");
        return false;
    }
    if (desk_cfg_key_eq(key, "verify_timeout") || desk_cfg_key_eq(key, "readback_wait") ||
        desk_cfg_key_eq(key, "input_seed")) {
        return desk_cfg_on_scalar(key, line, ctx);
    }
    return desk_cfg_dispatch_work(key, line, ctx);
}

static bool desk_cfg_next_line(core_str_t text, size_t *pos, desk_ctl_span *out_line) {
    size_t start = *pos;
    size_t cur = start;
    while (cur < text.len && text.ptr[cur] != '\n') {
        unsigned char byte = (unsigned char)text.ptr[cur];
        if (core_ascii_control(byte)) return false;
        cur++;
    }
    if (cur - start > DESK_CTL_LINE_MAX) return false;
    out_line->ptr = text.ptr + start;
    out_line->len = cur - start;
    *pos = cur < text.len ? cur + 1u : cur;
    return true;
}

static bool desk_cfg_scan_lines(core_str_t text, desk_cfg_ctx *ctx) {
    size_t pos = 0u;
    while (pos < text.len) {
        desk_ctl_span line;
        ctx->line_num++;
        if (!desk_cfg_next_line(text, &pos, &line)) {
            desk_ctl_set_err(ctx->err, ctx->line_num, "bad_line_chars");
            return false;
        }
        if (line.len == 0u) continue;
        if (!desk_cfg_dispatch_line(line, ctx)) return false;
    }
    return true;
}

bool desk_ctl_parse_settings(core_str_t text, core_str_t verifier_secret,
                             desk_ctl_parsed *out, desk_ctl_parse_err *err) {
    desk_cfg_ctx ctx = {.verifier_secret = verifier_secret, .out = out, .err = err};
    if (out == NULL) return false;
    memset(out, 0, sizeof *out);
    if (err != NULL) memset(err, 0, sizeof *err);
    if (text.ptr == NULL && text.len > 0u) {
        desk_ctl_set_err(err, 0u, "bad_settings_arg");
        return false;
    }
    if (text.len > DESK_CTL_SETTINGS_FILE_MAX) {
        desk_ctl_set_err(err, 0u, "settings_too_large");
        return false;
    }
    if (!desk_cfg_scan_lines(text, &ctx)) return false;
    if (out->has_page_plan_ref != out->has_page_site_ref) {
        desk_ctl_set_err(err, 0u, "page_plan_without_its_pair");
        return false;
    }
    return true;
}
