#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "lib/base/core/bytes.h"
#include "lib/base/core/units.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/work/club_calls/club_calls.h"
#include "systems/desk/work/evidence/evidence.h"
#include "systems/desk/work/run/run.h"
#include "systems/desk/work/verify_client/verify_client.h"

enum {
    DESK_ST_BODY_MAX = DESK_CTL_STATUS_BUF_MAX - 41,
    DESK_ST_TRUNCATED_RESERVE = 24,
    DESK_ST_FACTS_RESERVE = 256
};

static const char *desk_st_find_evidence_hex(const desk_app *app, desk_ctl_state *ctl,
                                             uint32_t run_id, char hex_buf[DESK_CTL_HASH_SIGNS + 1u]) {
    uint32_t ebytes = 0u;
    const evidence_state *evi = desk_app_selector_state(app, app->sel_evidence, &ebytes);
    uint32_t count;
    uint64_t best_seq = 0u;
    bool found = false;
    if (evi == NULL || ebytes != sizeof *evi || run_id == 0u) return "none";
    count = evidence_list_run(evi, run_id, ctl->ev_items, DESK_CTL_EVIDENCE_ITEMS_MAX);
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (ctl->ev_items[idx].kind == EVIDENCE_ITEM_FRAME &&
            (!found || ctl->ev_items[idx].order_seq >= best_seq)) {
            best_seq = ctl->ev_items[idx].order_seq;
            desk_ctl_hex_lower(ctl->ev_items[idx].hash, WORK_HASH_BYTES, hex_buf);
            found = true;
        }
    }
    hex_buf[DESK_CTL_HASH_SIGNS] = '\0';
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
    return (uint64_t)(info->rest_until_us / CORE_MICROS_PER_SECOND);
}

static void desk_st_put_site_rest(core_buf_t *out, core_str_t name,
                                  const site_rest_site_info *info) {
    desk_st_put_site_u64(out, name, "resting_until_utc", desk_st_site_rest_sec(info));
    desk_st_put_site_u64(out, name, "rest_length_s", (uint64_t)info->rest_length_s);
    desk_st_put_site_u64(out, name, "warnings_7d", (uint64_t)info->warnings_7d);
}

static uint64_t desk_st_open_since(const site_rest_item_info *open_item) {
    if (open_item == NULL || open_item->opened_time_us <= 0) return 0u;
    return (uint64_t)(open_item->opened_time_us / CORE_MICROS_PER_SECOND);
}

static void desk_st_put_site_state(const desk_app *app, desk_ctl_state *ctl,
                                   const desk_st_site_req *req, core_buf_t *out) {
    uint8_t site_key[WORK_HASH_BYTES];
    const site_rest_item_info *open_item;
    site_rest_site_info info;
    char hex_buf[DESK_CTL_HASH_SIGNS + 1u];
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
    CORE_BUF_START(&fbuf, fallback);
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
        desk_st_site_req base = {.site_id = core_load_le16(srest->sites[idx].site_key),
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
    desk_st_put_i64(out, "console_lock_since_utc", since_us > 0 ? since_us / CORE_MICROS_PER_SECOND : 0);
    desk_ctl_status_put_kv(out, "landmark_check", desk_ctl_landmark_way(app));
    desk_ctl_status_put_kv(out, "monitor", run != NULL && !run_monitor_is_down(run) ? "up" : "down");
    desk_ctl_status_put_u64(out, "input_events_since_lock", ctl->obs.input_since_lock);
    desk_ctl_status_put_u64(out, "capture_events_since_lock", ctl->obs.capture_since_lock);
    if (desk_app_half_typed(app)) {
        desk_ctl_status_put_kv(out, "half_typed", "a half-typed character is open, press Escape once");
    }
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
    desk_st_put_i64(out, "last_club_stop_utc", ctl->obs.last_club_stop_utc);
    desk_ctl_status_put_kv(out, "last_club_stop", desk_st_club_stop_name(ctl->obs.last_club_stop));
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

static void desk_st_put_local_checks(const verify_client_state *client, core_buf_t *out) {
    if (client == NULL || out == NULL) return;
    if (verify_client_local_run_id(client) == 0u) return;
    desk_ctl_status_put_u64(out, "local_checks_asked", verify_client_local_asked(client));
    desk_ctl_status_put_u64(out, "local_checks_matched", verify_client_local_matched(client));
    desk_ctl_status_put_u64(out, "local_checks_model", verify_client_local_model(client));
    desk_ctl_status_put_u64(out, "local_checks_no", verify_client_local_no(client));
}

static const verify_client_state *desk_st_verify_client(const desk_app *app) {
    uint32_t bytes = 0u;
    uint16_t selector;
    const verify_client_state *state;
    if (app == NULL) return NULL;
    selector = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.verify_client");
    state = desk_app_selector_state(app, selector, &bytes);
    if (state == NULL || bytes != sizeof *state) return NULL;
    return state;
}

static void desk_st_put_body(const desk_app *app, desk_ctl_state *ctl,
                             int64_t now_utc_s, core_buf_t *out) {
    int64_t now_us = now_utc_s > 0 && now_utc_s < INT64_MAX / CORE_MICROS_PER_SECOND
                         ? now_utc_s * CORE_MICROS_PER_SECOND
                         : 0;
    desk_st_put_header(app, ctl, out);
    desk_st_put_outcomes(ctl, out);
    desk_st_put_sites(app, ctl, now_us, out);
    desk_st_put_local_checks(desk_st_verify_client(app), out);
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
                          const uint8_t digest[WORK_HASH_BYTES]) {
    core_buf_t full_buf;
    if (!core_buf_init(&full_buf, ctl->status_buf, sizeof ctl->status_buf)) return false;
    desk_st_put_i64(&full_buf, "updated_utc", now_sec);
    core_buf_put_str(&full_buf, body);
    if (core_buf_overflow(&full_buf)) return false;
    if (ctl->status_files.ops->replace(ctl->status_files.ctx,
                                       core_str_from_cstr(ctl->status_file_name),
                                       ctl->status_buf, core_buf_len(&full_buf), DESK_CTL_FILE_OWNER_ONLY) != PORTS_KFS_OK) {
        return false;
    }
    memcpy(ctl->last_status_hash, digest, WORK_HASH_BYTES);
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
                                       int64_t now_sec, uint8_t digest[WORK_HASH_BYTES]) {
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
    uint8_t digest[WORK_HASH_BYTES];
    bool changed;
    if (!desk_st_ready_to_write(app, ctl, &now_ms)) return false;
    now_sec = desk_st_wall_sec(ctl->wall);
    body = desk_st_build_digest(app, ctl, now_sec, digest);
    if (body.ptr == NULL) return false;
    changed = ctl->status_written == 0u || memcmp(digest, ctl->last_status_hash, WORK_HASH_BYTES) != 0;
    if (!force && !changed && desk_st_heartbeat_idle(ctl, now_ms)) return false;
    if (!desk_st_flush(ctl, now_sec, body, digest)) return false;
    ctl->last_status_ms = now_ms;
    ctl->status_writes++;
    return true;
}


