#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/work/club_calls/club_calls.h"
#include "systems/desk/work/evidence/evidence.h"
#include "systems/desk/work/run/run.h"

enum {
    DESK_ST_BODY_MAX = DESK_CTL_STATUS_BUF_MAX - 41,
    DESK_ST_TRUNCATED_RESERVE = 24,
    DESK_ST_FACTS_RESERVE = 128
};

void desk_ctl_status_put_kv(core_buf_t *out, const char *key, const char *val) {
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_char(out, '=');
    core_buf_put_str(out, core_str_from_cstr(val));
    core_buf_put_char(out, '\n');
}

void desk_ctl_status_put_u64(core_buf_t *out, const char *key, uint64_t val) {
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_char(out, '=');
    core_buf_put_u64(out, val);
    core_buf_put_char(out, '\n');
}

static void desk_st_put_i64(core_buf_t *out, const char *key, int64_t val) {
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_char(out, '=');
    if (val < 0) {
        core_buf_put_char(out, '-');
        uint64_t mag = val == INT64_MIN ? (uint64_t)INT64_MAX + 1u : (uint64_t)(-val);
        core_buf_put_u64(out, mag);
    } else {
        core_buf_put_u64(out, (uint64_t)val);
    }
    core_buf_put_char(out, '\n');
}

static const char *desk_st_lock_reason_name(uint8_t reason) {
    static const char *const names[9] = {
        "none", "start", "held", "unknown", "probe_timeout",
        "rest", "no_landmark", "landmark_pending", "signin",
    };
    return reason < 9u ? names[reason] : "unknown";
}

const char *desk_ctl_status_stop_reason_name(uint8_t reason) {
    static const char *const names[11] = {
        "none", "landmark_failed", "unexpected_screen", "preview_differs", "cap_reached",
        "person_at_console", "verifier_unavailable", "submit_gate_closed", "monitor_down", "vm_gone",
        "verifier_refused",
    };
    return (size_t)reason < sizeof names / sizeof names[0] ? names[reason] : "unknown";
}

static const char *desk_st_job_phase_name(const run_state *run) {
    static const char *const names[8] = {
        "idle", "running", "at_gate", "waiting_person", "done", "stopped", "unknown", "waiting_readback",
    };
    uint8_t state = run_current_state(run);
    if (run == NULL || !run_is_active(run)) return state < 8u ? names[state] : "none";
    if (run_waiting_readback(run)) return "waiting_readback";
    if (run_current_phase(run) == WORK_PHASE_ACT) return "act";
    if (run_current_phase(run) == WORK_PHASE_CAPTURE) return "capture";
    if (run_current_phase(run) == WORK_PHASE_CHECK) return "check";
    return state < 8u ? names[state] : "running";
}

static const char *desk_st_claim_outcome_name(uint8_t code) {
    static const char *const names[6] = {"none", "job", "empty", "bad_job", "refused", "failed"};
    return code < 6u ? names[code] : "none";
}

static const char *desk_st_report_outcome_name(uint8_t code) {
    static const char *const names[5] = {"none", "acked", "lease_lost", "job_unknown", "not_allowed"};
    return code < 5u ? names[code] : "none";
}

static void desk_st_put_job(core_buf_t *out, const club_calls_state *club, const run_state *run) {
    if (club != NULL && club->has_active_job != 0u) {
        char hex[33];
        desk_ctl_hex_lower(club->active_job.job_id, WORK_CLUB_ID_BYTES, hex);
        hex[32] = '\0';
        desk_ctl_status_put_kv(out, "job", hex);
    } else if (run != NULL && run_is_active(run)) {
        char hex[33];
        desk_ctl_hex_lower(run->active_job_id, WORK_JOB_ID_BYTES, hex);
        hex[32] = '\0';
        desk_ctl_status_put_kv(out, "job", hex);
    } else {
        desk_ctl_status_put_kv(out, "job", "none");
    }
    desk_ctl_status_put_u64(out, "job_step", run != NULL && run_is_active(run) ? run_current_step(run) : 0u);
    desk_ctl_status_put_kv(out, "job_phase", desk_st_job_phase_name(run));
}

static void desk_st_put_site_prefix(core_buf_t *out, core_str_t name, const char *field) {
    core_buf_put_str(out, core_str_from_cstr("site."));
    core_buf_put_str(out, name);
    core_buf_put_char(out, '.');
    core_buf_put_str(out, core_str_from_cstr(field));
    core_buf_put_char(out, '=');
}

static const char *desk_st_find_evidence_hex(const desk_app *app, desk_ctl_state *ctl,
                                             uint32_t run_id, char hex_buf[65]) {
    uint32_t ebytes = 0u;
    const evidence_state *evi = desk_app_selector_state(app, app->sel_evidence, &ebytes);
    uint32_t count;
    uint64_t best_seq = 0u;
    bool found = false;
    if (evi == NULL || ebytes != sizeof *evi || run_id == 0u) return "none";
    count = evidence_list_run(evi, run_id, ctl->ev_items, 64u);
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (ctl->ev_items[idx].kind == EVIDENCE_ITEM_FRAME &&
            (!found || ctl->ev_items[idx].order_seq >= best_seq)) {
            best_seq = ctl->ev_items[idx].order_seq;
            desk_ctl_hex_lower(ctl->ev_items[idx].hash, WORK_HASH_BYTES, hex_buf);
            found = true;
        }
    }
    hex_buf[64] = '\0';
    return found ? hex_buf : "none";
}

static const site_rest_item_info *desk_st_find_open(const desk_ctl_state *ctl, uint32_t open_count,
                                                    const uint8_t site_key[WORK_HASH_BYTES]) {
    for (uint32_t idx = 0u; idx < open_count; idx++) {
        if (memcmp(ctl->open_items[idx].site_key, site_key, WORK_HASH_BYTES) == 0) {
            return &ctl->open_items[idx];
        }
    }
    return NULL;
}

typedef struct desk_st_site_req {
    core_str_t name;
    uint16_t site_id;
    uint16_t reserved;
    uint32_t open_count;
    int64_t now_us;
} desk_st_site_req;

static void desk_st_put_site_u64(core_buf_t *out, core_str_t name, const char *field, uint64_t val) {
    desk_st_put_site_prefix(out, name, field);
    core_buf_put_u64(out, val);
    core_buf_put_char(out, '\n');
}

static void desk_st_put_site_str(core_buf_t *out, core_str_t name, const char *field, const char *val) {
    desk_st_put_site_prefix(out, name, field);
    core_buf_put_str(out, core_str_from_cstr(val));
    core_buf_put_char(out, '\n');
}

static void desk_st_get_site(const desk_app *app, const uint8_t site_key[WORK_HASH_BYTES],
                             int64_t now_us, site_rest_site_info *info) {
    const site_rest_state *srest = desk_app_selector_state(app, app->sel_site_rest, NULL);
    memset(info, 0, sizeof *info);
    if (srest == NULL || !site_rest_get_site(srest, site_key, now_us, info)) {
        info->enabled = 1u;
    }
}

static uint64_t desk_st_site_rest_sec(const site_rest_site_info *info) {
    if (info->resting == 0u || info->rest_until_us <= 0) return 0u;
    return (uint64_t)(info->rest_until_us / INT64_C(1000000));
}

static void desk_st_put_site_rest(core_buf_t *out, core_str_t name,
                                  const site_rest_site_info *info) {
    desk_st_put_site_u64(out, name, "resting_until_utc", desk_st_site_rest_sec(info));
    desk_st_put_site_u64(out, name, "rest_length_s", (uint64_t)info->rest_length_s);
    desk_st_put_site_u64(out, name, "warnings_7d", (uint64_t)info->warnings_7d);
}

static uint64_t desk_st_open_since(const site_rest_item_info *open_item) {
    if (open_item == NULL || open_item->opened_time_us <= 0) return 0u;
    return (uint64_t)(open_item->opened_time_us / INT64_C(1000000));
}

static void desk_st_put_site_state(const desk_app *app, desk_ctl_state *ctl,
                                   const desk_st_site_req *req, core_buf_t *out) {
    uint8_t site_key[WORK_HASH_BYTES];
    const site_rest_item_info *open_item;
    site_rest_site_info info;
    char hex_buf[65];
    site_rest_site_key(req->site_id, site_key);
    desk_st_get_site(app, site_key, req->now_us, &info);
    open_item = desk_st_find_open(ctl, req->open_count, site_key);
    desk_st_put_site_rest(out, req->name, &info);
    desk_st_put_site_str(out, req->name, "stopped", open_item != NULL ? "true" : "false");
    desk_st_put_site_str(out, req->name, "stop_reason",
                         open_item != NULL ? desk_ctl_status_stop_reason_name(open_item->stop_reason)
                                           : "none");
    desk_st_put_site_u64(out, req->name, "stop_since_utc", desk_st_open_since(open_item));
    desk_st_put_site_str(out, req->name, "evidence_hash",
                         open_item != NULL ? desk_st_find_evidence_hex(app, ctl, open_item->run_id, hex_buf)
                                           : "none");
}

static void desk_st_put_one_site(const desk_app *app, desk_ctl_state *ctl,
                                 const desk_st_site_req *req, core_buf_t *out) {
    const club_calls_state *club = desk_app_selector_state(app, app->sel_club_calls, NULL);
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_site_info info;
    site_rest_site_key(req->site_id, site_key);
    desk_st_get_site(app, site_key, req->now_us, &info);
    desk_st_put_site_str(out, req->name, "enabled", info.enabled != 0u ? "true" : "false");
    desk_st_put_site_str(out, req->name, "in_hours", club_calls_hours_allow(club, req->now_us) ? "true" : "false");
    desk_st_put_site_state(app, ctl, req, out);
}

static bool desk_st_site_listed(const desk_ctl_parsed *cfg, uint16_t site_id) {
    for (uint32_t idx = 0u; idx < cfg->site_count; idx++) {
        if (cfg->sites[idx].site_id == site_id) return true;
    }
    return false;
}

static bool desk_st_site_fits(const core_buf_t *out, size_t block_len) {
    size_t used = core_buf_len(out);
    size_t limit = DESK_ST_BODY_MAX - DESK_ST_TRUNCATED_RESERVE - DESK_ST_FACTS_RESERVE;
    if (used > limit) return false;
    return block_len <= limit - used;
}

static bool desk_st_append_site(const desk_app *app, desk_ctl_state *ctl,
                                const desk_st_site_req *req, core_buf_t *out) {
    core_buf_t site_buf;
    if (!core_buf_init(&site_buf, ctl->status_site_buf, sizeof ctl->status_site_buf)) return false;
    desk_st_put_one_site(app, ctl, req, &site_buf);
    if (core_buf_overflow(&site_buf)) return false;
    if (!desk_st_site_fits(out, core_buf_len(&site_buf))) return false;
    core_buf_put_str(out, core_buf_str(&site_buf));
    return !core_buf_overflow(out);
}

static bool desk_st_put_unlisted_site(const desk_app *app, desk_ctl_state *ctl,
                                      const desk_st_site_req *base, core_buf_t *out) {
    char fallback[24];
    core_buf_t fbuf;
    desk_st_site_req req = *base;
    if (base->site_id == 0u || desk_st_site_listed(&ctl->active_settings, base->site_id)) return true;
    (void)core_buf_init(&fbuf, fallback, sizeof fallback);
    core_buf_put_str(&fbuf, core_str_from_cstr("site_"));
    core_buf_put_u64(&fbuf, base->site_id);
    req.name = core_buf_str(&fbuf);
    return desk_st_append_site(app, ctl, &req, out);
}

typedef struct desk_st_site_ctx {
    const desk_app *app;
    desk_ctl_state *ctl;
    core_buf_t *out;
    uint32_t open_count;
    int64_t now_us;
} desk_st_site_ctx;

static bool desk_st_put_listed_sites(const desk_st_site_ctx *ctx) {
    for (uint32_t idx = 0u; idx < ctx->ctl->active_settings.site_count; idx++) {
        const desk_ctl_site_map *map = &ctx->ctl->active_settings.sites[idx];
        desk_st_site_req req = {.name = {map->name, map->name_len}, .site_id = map->site_id,
                                .open_count = ctx->open_count, .now_us = ctx->now_us};
        if (!desk_st_append_site(ctx->app, ctx->ctl, &req, ctx->out)) return false;
    }
    return true;
}

static bool desk_st_put_unlisted_sites(const desk_st_site_ctx *ctx) {
    const site_rest_state *srest = desk_app_selector_state(ctx->app, ctx->app->sel_site_rest, NULL);
    if (srest == NULL) return true;
    for (uint32_t idx = 0u; idx < SITE_REST_MAX_SITES; idx++) {
        uint32_t raw_id = (uint32_t)srest->sites[idx].site_key[0] |
                          ((uint32_t)srest->sites[idx].site_key[1] << 8u);
        desk_st_site_req base = {.site_id = desk_ctl_u16_from_u32(raw_id),
                                 .open_count = ctx->open_count, .now_us = ctx->now_us};
        if (srest->sites[idx].used != 0u &&
            !desk_st_put_unlisted_site(ctx->app, ctx->ctl, &base, ctx->out)) {
            return false;
        }
    }
    return true;
}

static void desk_st_put_sites(const desk_app *app, desk_ctl_state *ctl,
                              int64_t now_us, core_buf_t *out) {
    const site_rest_state *srest = desk_app_selector_state(app, app->sel_site_rest, NULL);
    desk_st_site_ctx ctx = {.app = app, .ctl = ctl, .out = out,
                            .open_count = srest != NULL
                                              ? site_rest_list_open(srest, ctl->open_items, SITE_REST_MAX_ITEMS)
                                              : 0u,
                            .now_us = now_us};
    bool complete = desk_st_put_listed_sites(&ctx);
    if (complete) complete = desk_st_put_unlisted_sites(&ctx);
    if (!complete) desk_ctl_status_put_kv(out, "sites_truncated", "true");
}

static void desk_st_put_header(const desk_app *app, const desk_ctl_state *ctl, core_buf_t *out) {
    const console_lock_state *con = desk_app_selector_state(app, app->sel_console, NULL);
    const run_state *run = desk_app_selector_state(app, app->sel_run, NULL);
    const club_calls_state *club = desk_app_selector_state(app, app->sel_club_calls, NULL);
    bool locked = con == NULL || !console_lock_work_allowed(con);
    int64_t since_us = con == NULL ? 0 : console_lock_last_change_time(con);
    desk_ctl_status_put_kv(out, "console_locked", locked ? "true" : "false");
    desk_ctl_status_put_kv(out, "console_lock_reason", desk_st_lock_reason_name(console_lock_reason(con)));
    desk_st_put_i64(out, "console_lock_since_utc", since_us > 0 ? since_us / INT64_C(1000000) : 0);
    desk_ctl_status_put_kv(out, "monitor", run != NULL && !run_monitor_is_down(run) ? "up" : "down");
    desk_ctl_status_put_u64(out, "input_events_since_lock", ctl->obs.input_since_lock);
    desk_ctl_status_put_u64(out, "capture_events_since_lock", ctl->obs.capture_since_lock);
    desk_st_put_job(out, club, run);
}

static void desk_st_put_last_control(const desk_ctl_state *ctl, core_buf_t *out) {
    desk_ctl_status_put_kv(out, "last_control_site",
                   ctl->last_control_site[0] != '\0' ? ctl->last_control_site : "none");
    desk_ctl_status_put_kv(out, "last_control_command",
                   ctl->last_control_command[0] != '\0' ? ctl->last_control_command : "none");
    desk_ctl_status_put_kv(out, "last_control_outcome",
                   ctl->last_control_outcome[0] != '\0' ? ctl->last_control_outcome : "none");
    desk_ctl_status_put_kv(out, "last_control_reason",
                   ctl->last_control_reason[0] != '\0' ? ctl->last_control_reason : "none");
}

static void desk_st_put_outcomes(const desk_ctl_state *ctl, core_buf_t *out) {
    desk_st_put_i64(out, "last_claim_utc", ctl->obs.last_claim_utc);
    desk_ctl_status_put_kv(out, "last_claim_outcome", desk_st_claim_outcome_name(ctl->obs.last_claim_outcome));
    desk_st_put_i64(out, "last_report_utc", ctl->obs.last_report_utc);
    desk_ctl_status_put_kv(out, "last_report_outcome", desk_st_report_outcome_name(ctl->obs.last_report_outcome));
    desk_ctl_status_put_u64(out, "settings_errors", ctl->settings_errors);
    desk_ctl_status_put_u64(out, "settings_error_line", ctl->settings_error_line);
    desk_ctl_status_put_kv(out, "settings_error_reason",
                   ctl->settings_error_reason[0] != '\0' ? ctl->settings_error_reason : "none");
    desk_ctl_status_put_u64(out, "spool_ignored", ctl->spool_ignored);
    desk_ctl_status_put_kv(out, "last_clear_site", ctl->last_clear_site[0] != '\0' ? ctl->last_clear_site : "none");
    desk_ctl_status_put_kv(out, "last_clear_outcome",
                   ctl->last_clear_outcome[0] != '\0' ? ctl->last_clear_outcome : "none");
    desk_ctl_status_put_kv(out, "last_clear_reason",
                   ctl->last_clear_reason[0] != '\0' ? ctl->last_clear_reason : "none");
    desk_st_put_last_control(ctl, out);
}

static const evidence_state *desk_st_evidence(const desk_app *app) {
    uint32_t bytes = 0u;
    const evidence_state *evi;
    if (app == NULL) return NULL;
    evi = desk_app_selector_state(app, app->sel_evidence, &bytes);
    if (evi == NULL || bytes != sizeof *evi) return NULL;
    return evi;
}

static void desk_st_put_body(const desk_app *app, desk_ctl_state *ctl,
                             int64_t now_utc_s, core_buf_t *out) {
    int64_t now_us = now_utc_s > 0 && now_utc_s < INT64_MAX / INT64_C(1000000)
                         ? now_utc_s * INT64_C(1000000)
                         : 0;
    desk_st_put_header(app, ctl, out);
    desk_st_put_outcomes(ctl, out);
    desk_st_put_sites(app, ctl, now_us, out);
    desk_ctl_status_put_facts(desk_st_evidence(app), ctl, now_utc_s, out);
}

bool desk_ctl_render_status(const desk_app *app, desk_ctl_state *ctl,
                            int64_t now_utc_s, core_buf_t *out) {
    if (app == NULL || ctl == NULL || out == NULL) return false;
    desk_st_put_i64(out, "updated_utc", now_utc_s);
    desk_st_put_body(app, ctl, now_utc_s, out);
    return !core_buf_overflow(out);
}

static int64_t desk_st_wall_sec(ports_wall_t wall) {
    ports_wall_time_t now = {0};
    if (wall.ops == NULL || wall.ops->now_utc == NULL) return 0;
    if (wall.ops->now_utc(wall.ctx, &now) != PORTS_WALL_OK || now.sec < 0) return 0;
    return now.sec;
}

static bool desk_st_rate_limited(const desk_ctl_state *ctl, uint64_t now_ms) {
    return ctl->status_written != 0u && now_ms >= ctl->last_status_ms &&
           now_ms - ctl->last_status_ms < DESK_CTL_STATUS_MIN_INTERVAL_MS;
}

static bool desk_st_heartbeat_idle(const desk_ctl_state *ctl, uint64_t now_ms) {
    return ctl->status_dirty == 0u && now_ms >= ctl->last_status_ms &&
           now_ms - ctl->last_status_ms < DESK_CTL_STATUS_HEARTBEAT_MS;
}

static bool desk_st_flush(desk_ctl_state *ctl, int64_t now_sec, core_str_t body,
                          const uint8_t digest[32]) {
    core_buf_t full_buf;
    if (!core_buf_init(&full_buf, ctl->status_buf, sizeof ctl->status_buf)) return false;
    desk_st_put_i64(&full_buf, "updated_utc", now_sec);
    core_buf_put_str(&full_buf, body);
    if (core_buf_overflow(&full_buf)) return false;
    if (ctl->status_files.ops->replace(ctl->status_files.ctx,
                                       core_str_from_cstr(ctl->status_file_name),
                                       ctl->status_buf, core_buf_len(&full_buf), 0600u) != PORTS_KFS_OK) {
        return false;
    }
    memcpy(ctl->last_status_hash, digest, 32u);
    ctl->status_written = 1u;
    ctl->status_dirty = 0u;
    return true;
}

static bool desk_st_ready_to_write(const desk_app *app, const desk_ctl_state *ctl, uint64_t *now_ms) {
    if (app == NULL || ctl == NULL || ctl->has_status == 0u || ctl->mono.ops == NULL) return false;
    *now_ms = ctl->mono.ops->now_ms(ctl->mono.ctx);
    return !desk_st_rate_limited(ctl, *now_ms);
}

static core_str_t desk_st_build_digest(const desk_app *app, desk_ctl_state *ctl,
                                       int64_t now_sec, uint8_t digest[32]) {
    core_buf_t body_buf;
    core_str_t empty = {NULL, 0u};
    if (!core_buf_init(&body_buf, ctl->status_cmp_buf, sizeof ctl->status_cmp_buf)) return empty;
    desk_st_put_body(app, ctl, now_sec, &body_buf);
    if (core_buf_overflow(&body_buf)) return empty;
    if (!sha256_of(ctl->status_cmp_buf, core_buf_len(&body_buf), digest)) return empty;
    return core_buf_str(&body_buf);
}

bool desk_ctl_maybe_write_status(const desk_app *app, desk_ctl_state *ctl, bool force) {
    uint64_t now_ms = 0u;
    int64_t now_sec;
    core_str_t body;
    uint8_t digest[32];
    bool changed;
    if (!desk_st_ready_to_write(app, ctl, &now_ms)) return false;
    now_sec = desk_st_wall_sec(ctl->wall);
    body = desk_st_build_digest(app, ctl, now_sec, digest);
    if (body.ptr == NULL) return false;
    changed = ctl->status_written == 0u || memcmp(digest, ctl->last_status_hash, 32u) != 0;
    if (!force && !changed && desk_st_heartbeat_idle(ctl, now_ms)) return false;
    if (!desk_st_flush(ctl, now_sec, body, digest)) return false;
    ctl->last_status_ms = now_ms;
    ctl->status_writes++;
    return true;
}

static bool desk_st_find_updated(core_str_t text, int64_t *out_sec) {
    size_t pos = 0u;
    while (pos < text.len) {
        size_t start = pos;
        while (pos < text.len && text.ptr[pos] != '\n') pos++;
        if (pos - start > 12u && memcmp(text.ptr + start, "updated_utc=", 12u) == 0) {
            desk_ctl_span val = {text.ptr + start + 12u, pos - start - 12u};
            return desk_ctl_parse_i64_span(val, out_sec) && *out_sec >= 0;
        }
        if (pos < text.len) pos++;
    }
    return false;
}

static bool desk_st_stale_msg(int64_t updated, core_buf_t *out_msg) {
    core_buf_put_str(out_msg, core_str_from_cstr("worker=not_running\nreason=stale\n"));
    desk_st_put_i64(out_msg, "updated_utc", updated);
    return false;
}

bool desk_ctl_eval_status_text(core_str_t text, int64_t now_utc_s, uint32_t max_age_s,
                               core_buf_t *out_msg) {
    int64_t updated = 0;
    if (out_msg == NULL) return false;
    if (text.ptr == NULL || text.len == 0u) {
        core_buf_put_str(out_msg, core_str_from_cstr("worker=not_running\nreason=missing\n"));
        return false;
    }
    if (!desk_st_find_updated(text, &updated)) {
        core_buf_put_str(out_msg, core_str_from_cstr("worker=not_running\nreason=bad_file\n"));
        return false;
    }
    if (now_utc_s < 0 || (now_utc_s > updated && (uint64_t)(now_utc_s - updated) > max_age_s)) {
        return desk_st_stale_msg(updated, out_msg);
    }
    core_buf_put_str(out_msg, core_str_from_cstr("worker=running\n"));
    core_buf_put_str(out_msg, text);
    if (text.ptr[text.len - 1u] != '\n') core_buf_put_char(out_msg, '\n');
    return true;
}
