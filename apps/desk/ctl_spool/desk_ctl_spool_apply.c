#include <string.h>

#include "apps/desk/ctl_spool/desk_ctl_spool.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/work/run/run.h"

enum {
    DESK_SPA_USEC_PER_SEC = 1000000,
    DESK_SPA_SEC_PER_MIN = 60
};

typedef struct desk_sp_note {
    core_str_t site;
    const char *outcome;
    const char *reason;
    uint8_t kind;
    uint8_t reserved[3];
} desk_sp_note;

typedef struct desk_sp_scan_ctx {
    uint8_t site_key[WORK_HASH_BYTES];
    int64_t req_time_us;
    int64_t rest_until_us;
    uint8_t kind;
    uint8_t enabled;
    uint8_t found;
    uint8_t reserved;
} desk_sp_scan_ctx;

static const char *desk_sp_success_name(uint8_t kind) {
    if (kind == DESK_CTL_REQ_CLEAR) return "cleared";
    if (kind == DESK_CTL_REQ_REST) return "rested";
    if (kind == DESK_CTL_REQ_ENABLE) return "enabled";
    if (kind == DESK_CTL_REQ_DISABLE) return "disabled";
    if (kind == DESK_CTL_REQ_LOOK) return "released";
    if (kind == DESK_CTL_REQ_YES) return "given";
    if (kind == DESK_CTL_REQ_NOLOOK || kind == DESK_CTL_REQ_NOYES) return "taken_back";
    return "none";
}

static uint8_t desk_sp_turns_on(uint8_t kind) {
    return kind == DESK_CTL_REQ_ENABLE || kind == DESK_CTL_REQ_LOOK || kind == DESK_CTL_REQ_YES ? 1u : 0u;
}

static int64_t desk_sp_rest_until(const desk_ctl_clear_req *req) {
    int64_t delta = (int64_t)req->minutes * (int64_t)DESK_SPA_SEC_PER_MIN *
                    (int64_t)DESK_SPA_USEC_PER_SEC;
    if (req->req_time_us > INT64_MAX - delta) return INT64_MAX;
    return req->req_time_us + delta;
}

static void desk_sp_copy_text(char *dst, size_t cap, const char *src) {
    size_t len = src == NULL ? 0u : strlen(src);
    if (len >= cap) len = cap - 1u;
    memset(dst, 0, cap);
    if (len > 0u) memcpy(dst, src, len);
}

static void desk_sp_copy_site(char *dst, size_t cap, core_str_t site) {
    size_t len = site.ptr == NULL ? 0u : site.len;
    if (len >= cap) len = cap - 1u;
    memset(dst, 0, cap);
    if (len > 0u) memcpy(dst, site.ptr, len);
}

static void desk_sp_set_outcome(desk_ctl_state *ctl, const desk_sp_note *note) {
    const char *command = desk_ctl_request_name(note->kind);
    desk_sp_copy_site(ctl->last_control_site, sizeof ctl->last_control_site, note->site);
    desk_sp_copy_text(ctl->last_control_command, sizeof ctl->last_control_command,
                      command == NULL ? "unknown" : command);
    desk_sp_copy_text(ctl->last_control_outcome, sizeof ctl->last_control_outcome, note->outcome);
    desk_sp_copy_text(ctl->last_control_reason, sizeof ctl->last_control_reason, note->reason);
    if (note->kind == DESK_CTL_REQ_CLEAR) {
        desk_sp_copy_site(ctl->last_clear_site, sizeof ctl->last_clear_site, note->site);
        desk_sp_copy_text(ctl->last_clear_outcome, sizeof ctl->last_clear_outcome, note->outcome);
        desk_sp_copy_text(ctl->last_clear_reason, sizeof ctl->last_clear_reason, note->reason);
    }
    ctl->status_dirty = 1u;
}

static desk_sp_note desk_sp_note_for_req(const desk_ctl_clear_req *req,
                                         const char *outcome, const char *reason) {
    desk_sp_note note = {.site = {req->site_name, req->site_len}, .outcome = outcome,
                         .reason = reason, .kind = req->kind};
    return note;
}

static void desk_sp_scan_from_req(const desk_ctl_clear_req *req,
                                  const uint8_t site_key[WORK_HASH_BYTES],
                                  desk_sp_scan_ctx *scan) {
    memset(scan, 0, sizeof *scan);
    memcpy(scan->site_key, site_key, WORK_HASH_BYTES);
    scan->req_time_us = req->req_time_us;
    scan->kind = req->kind;
    scan->rest_until_us = desk_sp_rest_until(req);
    scan->enabled = desk_sp_turns_on(req->kind);
}

static void desk_sp_scan_from_pending(const desk_ctl_pending_clear *pending, desk_sp_scan_ctx *scan) {
    memset(scan, 0, sizeof *scan);
    memcpy(scan->site_key, pending->site_key, WORK_HASH_BYTES);
    scan->req_time_us = pending->req_time_us;
    scan->kind = pending->kind;
    scan->rest_until_us = pending->rest_until_us;
    scan->enabled = pending->enabled;
}

static bool desk_sp_match_clear(const desk_sp_scan_ctx *scan, const rawfile_record *record) {
    work_site_cleared cleared;
    if (record->head.kind != WORK_SITE_CLEARED || record->head.len < sizeof cleared ||
        record->payload == NULL) return false;
    memcpy(&cleared, record->payload, sizeof cleared);
    return cleared.cleared_time_us == scan->req_time_us &&
           memcmp(cleared.site_key, scan->site_key, WORK_HASH_BYTES) == 0;
}

static bool desk_sp_match_enabled(const desk_sp_scan_ctx *scan, const rawfile_record *record) {
    work_site_enabled_set changed;
    if (record->head.kind != WORK_SITE_ENABLED_SET || record->head.len < sizeof changed ||
        record->payload == NULL) return false;
    memcpy(&changed, record->payload, sizeof changed);
    return changed.changed_time_us == scan->req_time_us &&
           changed.enabled == scan->enabled &&
           memcmp(changed.site_key, scan->site_key, WORK_HASH_BYTES) == 0;
}

static bool desk_sp_match_rested(const desk_sp_scan_ctx *scan, const rawfile_record *record) {
    work_site_rested rested;
    if (record->head.kind != WORK_SITE_RESTED || record->head.len < sizeof rested ||
        record->payload == NULL) return false;
    memcpy(&rested, record->payload, sizeof rested);
    return rested.requested_time_us == scan->req_time_us &&
           rested.rest_until_us == scan->rest_until_us &&
           memcmp(rested.site_key, scan->site_key, WORK_HASH_BYTES) == 0;
}

static bool desk_sp_match_looking(const desk_sp_scan_ctx *scan, const rawfile_record *record) {
    work_site_looking_set changed;
    if (record->head.kind != WORK_SITE_LOOKING_SET || record->head.len < sizeof changed ||
        record->payload == NULL) return false;
    memcpy(&changed, record->payload, sizeof changed);
    return changed.changed_time_us == scan->req_time_us && changed.released == scan->enabled &&
           changed.sender == WORK_SENT_BY_HOST &&
           memcmp(changed.site_key, scan->site_key, WORK_HASH_BYTES) == 0;
}

static bool desk_sp_match_yes(const desk_sp_scan_ctx *scan, const rawfile_record *record) {
    work_run_yes_set changed;
    if (record->head.kind != WORK_RUN_YES_SET || record->head.len < sizeof changed || record->payload == NULL) return false;
    memcpy(&changed, record->payload, sizeof changed);
    return changed.given_time_us == scan->req_time_us && changed.given == scan->enabled && changed.sender == WORK_SENT_BY_HOST &&
           memcmp(changed.site_key, scan->site_key, WORK_HASH_BYTES) == 0;
}

static bool desk_sp_record_matches(const desk_sp_scan_ctx *scan, const rawfile_record *record) {
    if (scan->kind == DESK_CTL_REQ_CLEAR) return desk_sp_match_clear(scan, record);
    if (scan->kind == DESK_CTL_REQ_REST) return desk_sp_match_rested(scan, record);
    if (scan->kind == DESK_CTL_REQ_ENABLE || scan->kind == DESK_CTL_REQ_DISABLE) {
        return desk_sp_match_enabled(scan, record);
    }
    if (scan->kind == DESK_CTL_REQ_LOOK || scan->kind == DESK_CTL_REQ_NOLOOK) {
        return desk_sp_match_looking(scan, record);
    }
    if (scan->kind == DESK_CTL_REQ_YES || scan->kind == DESK_CTL_REQ_NOYES) return desk_sp_match_yes(scan, record);
    return false;
}

static bool desk_sp_visit_stored(void *context, const rawfile_record *record) {
    desk_sp_scan_ctx *scan = context;
    if (record->type != RAWFILE_EVENT) return true;
    if (!desk_sp_record_matches(scan, record)) return true;
    scan->found = 1u;
    return false;
}

static bool desk_sp_scan_stored(desk_app *app, const desk_sp_scan_ctx *wanted) {
    desk_sp_scan_ctx scan = *wanted;
    if (evhost_scan(&app->host, desk_sp_visit_stored, &scan) != EVHOST_OK) return false;
    return scan.found != 0u;
}

static bool desk_sp_already_stored(desk_app *app, const desk_ctl_clear_req *req,
                                   const uint8_t site_key[WORK_HASH_BYTES]) {
    desk_sp_scan_ctx scan;
    desk_sp_scan_from_req(req, site_key, &scan);
    return desk_sp_scan_stored(app, &scan);
}

static bool desk_sp_pending_stored(desk_app *app, const desk_ctl_pending_clear *pending) {
    desk_sp_scan_ctx scan;
    desk_sp_scan_from_pending(pending, &scan);
    return desk_sp_scan_stored(app, &scan);
}

static bool desk_sp_lookup_site_key(const desk_ctl_state *ctl, core_str_t name,
                                    uint8_t out_key[WORK_HASH_BYTES]) {
    memset(out_key, 0, WORK_HASH_BYTES);
    for (uint32_t index = 0u; index < ctl->active_settings.site_count; index++) {
        const desk_ctl_site_map *map = &ctl->active_settings.sites[index];
        if (map->name_len == name.len && memcmp(map->name, name.ptr, name.len) == 0) {
            site_rest_site_key(map->site_id, out_key);
            return true;
        }
    }
    return false;
}

void desk_ctl_spool_finish_pending(desk_app *app, desk_ctl_state *ctl) {
    core_str_t fname = {ctl->pending_clear.file_name, ctl->pending_clear.name_len};
    ports_kfs_err_t rem;
    if (ctl->pending_clear.refused_seen == 0u && !desk_sp_pending_stored(app, &ctl->pending_clear)) {
        return;
    }
    rem = ctl->spool_files.ops->remove(ctl->spool_files.ctx, fname);
    if (rem == PORTS_KFS_OK || rem == PORTS_KFS_E_NOT_FOUND) {
        ctl->pending_clear.active = 0u;
        ctl->pending_clear.refused_seen = 0u;
        ctl->status_dirty = 1u;
    }
}

static void desk_sp_queue_pending(desk_ctl_state *ctl, const desk_ctl_spool_ctx *ctx,
                                  const uint8_t site_key[WORK_HASH_BYTES], uint32_t person_id) {
    desk_sp_note note = desk_sp_note_for_req(ctx->req, desk_sp_success_name(ctx->req->kind), "none");
    memset(&ctl->pending_clear, 0, sizeof ctl->pending_clear);
    ctl->pending_clear.active = 1u;
    ctl->pending_clear.name_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(ctx->file_name.len));
    ctl->pending_clear.kind = ctx->req->kind;
    ctl->pending_clear.enabled = desk_sp_turns_on(ctx->req->kind);
    ctl->pending_clear.person_id = person_id;
    ctl->pending_clear.req_time_us = ctx->req->req_time_us;
    ctl->pending_clear.rest_until_us = ctx->req->kind == DESK_CTL_REQ_REST ? desk_sp_rest_until(ctx->req) : 0;
    memcpy(ctl->pending_clear.site_key, site_key, WORK_HASH_BYTES);
    memcpy(ctl->pending_clear.file_name, ctx->file_name.ptr, ctx->file_name.len);
    memcpy(ctl->pending_clear.site_name, ctx->req->site_name, ctx->req->site_len);
    desk_sp_set_outcome(ctl, &note);
}

static void desk_sp_reject(desk_ctl_state *ctl, const desk_ctl_spool_ctx *ctx,
                           const char *outcome, const char *reason) {
    desk_sp_note note = desk_sp_note_for_req(ctx->req, outcome, reason);
    (void)ctl->spool_files.ops->remove(ctl->spool_files.ctx, ctx->file_name);
    desk_sp_set_outcome(ctl, &note);
}

static bool desk_sp_clear_blocked(desk_app *app, desk_ctl_state *ctl,
                                  const desk_ctl_spool_ctx *ctx) {
    const console_lock_state *con = desk_app_selector_state(app, app->sel_console, NULL);
    const run_state *run = desk_app_selector_state(app, app->sel_run, NULL);
    if (con == NULL || !console_lock_work_allowed(con)) {
        desk_sp_reject(ctl, ctx, "refused", "console_locked");
        return true;
    }
    if (run != NULL && (run_is_active(run) || run->page_active != 0u)) {
        desk_sp_reject(ctl, ctx, "refused", "run_active");
        return true;
    }
    return false;
}

static bool desk_sp_look_blocked(const desk_app *app, desk_ctl_state *ctl, const desk_ctl_spool_ctx *ctx) {
    const desk_pages_plan *loaded = &app->memory->pages.loaded;
    if (!app->memory->pages.ready || !loaded->ready || loaded->site.name_len != ctx->req->site_len ||
        memcmp(loaded->site.name, ctx->req->site_name, ctx->req->site_len) != 0) {
        desk_sp_reject(ctl, ctx, "refused", "no_page_plan_of_site");
        return true;
    }
    if (!desk_pages_own_test(loaded)) {
        desk_sp_reject(ctl, ctx, "refused", "not_our_test_pages");
        return true;
    }
    return false;
}

static bool desk_sp_yes_blocked(desk_app *app, desk_ctl_state *ctl, const desk_ctl_spool_ctx *ctx) {
    const run_state *run = desk_app_selector_state(app, app->sel_run, NULL);
    if (desk_sp_look_blocked(app, ctl, ctx)) return true;
    if (memcmp(app->memory->pages.loaded.plan_hash, ctx->req->plan_hash, WORK_HASH_BYTES) != 0) {
        desk_sp_reject(ctl, ctx, "refused", "other_page_plan");
        return true;
    }
    if (run == NULL || run->page_active != 0u) {
        desk_sp_reject(ctl, ctx, "refused", "run_active");
        return true;
    }
    return false;
}

static bool desk_sp_blocked(desk_app *app, desk_ctl_state *ctl, const desk_ctl_spool_ctx *ctx) {
    if (ctx->req->kind == DESK_CTL_REQ_CLEAR) return desk_sp_clear_blocked(app, ctl, ctx);
    if (ctx->req->kind == DESK_CTL_REQ_YES) return desk_sp_yes_blocked(app, ctl, ctx);
    return ctx->req->kind == DESK_CTL_REQ_LOOK && desk_sp_look_blocked(app, ctl, ctx);
}

static bool desk_sp_push_looking(desk_app *app, const desk_ctl_clear_req *req,
                                 const uint8_t site_key[WORK_HASH_BYTES], uint32_t person_id) {
    work_site_looking_set event = {.changed_time_us = req->req_time_us, .person_id = person_id,
                                   .released = desk_sp_turns_on(req->kind), .sender = WORK_SENT_BY_HOST};
    memcpy(event.site_key, site_key, WORK_HASH_BYTES);
    if (event.released != 0u) memcpy(event.site_hash, app->memory->pages.loaded.site_hash, WORK_HASH_BYTES);
    return desk_app_push_input(app, WORK_SITE_LOOKING_SET, &event, sizeof event) == DESK_APP_OK;
}

static bool desk_sp_push_yes(desk_app *app, const desk_ctl_clear_req *req, const uint8_t site_key[WORK_HASH_BYTES], uint32_t person_id) {
    work_run_yes_set event = {.given_time_us = req->req_time_us, .person_id = person_id, .given = desk_sp_turns_on(req->kind),
                              .sender = WORK_SENT_BY_HOST};
    memcpy(event.site_key, site_key, WORK_HASH_BYTES);
    if (event.given != 0u) {
        event.end_time_us = req->req_time_us + (int64_t)WORK_YES_HOST_MOST_S * (int64_t)DESK_SPA_USEC_PER_SEC;
        memcpy(event.plan_hash, req->plan_hash, WORK_HASH_BYTES);
        memcpy(event.site_hash, app->memory->pages.loaded.site_hash, WORK_HASH_BYTES);
        memcpy(event.text_hash, req->text_hash, WORK_HASH_BYTES);
    }
    return desk_app_push_input(app, WORK_RUN_YES_SET, &event, sizeof event) == DESK_APP_OK;
}

static bool desk_sp_push_enabled(desk_app *app, const desk_ctl_clear_req *req,
                                 const uint8_t site_key[WORK_HASH_BYTES], uint32_t person_id) {
    work_site_enabled_set event = {.changed_time_us = req->req_time_us, .person_id = person_id,
                                   .enabled = req->kind == DESK_CTL_REQ_ENABLE ? 1u : 0u};
    memcpy(event.site_key, site_key, WORK_HASH_BYTES);
    return desk_app_push_input(app, WORK_SITE_ENABLED_SET, &event, sizeof event) == DESK_APP_OK;
}

static bool desk_sp_push_request(desk_app *app, const desk_ctl_clear_req *req,
                                 const uint8_t site_key[WORK_HASH_BYTES], uint32_t person_id) {
    if (req->kind == DESK_CTL_REQ_CLEAR) {
        work_site_cleared event = {.cleared_time_us = req->req_time_us, .person_id = person_id,
                                   .stop_reason = WORK_STOP_NONE};
        memcpy(event.site_key, site_key, WORK_HASH_BYTES);
        return desk_app_push_input(app, WORK_SITE_CLEARED, &event, sizeof event) == DESK_APP_OK;
    }
    if (req->kind == DESK_CTL_REQ_REST) {
        work_site_rested event = {.rest_until_us = desk_sp_rest_until(req),
                                  .requested_time_us = req->req_time_us, .person_id = person_id};
        memcpy(event.site_key, site_key, WORK_HASH_BYTES);
        return desk_app_push_input(app, WORK_SITE_RESTED, &event, sizeof event) == DESK_APP_OK;
    }
    if (req->kind == DESK_CTL_REQ_LOOK || req->kind == DESK_CTL_REQ_NOLOOK) {
        return desk_sp_push_looking(app, req, site_key, person_id);
    }
    if (req->kind == DESK_CTL_REQ_YES || req->kind == DESK_CTL_REQ_NOYES) {
        return desk_sp_push_yes(app, req, site_key, person_id);
    }
    return desk_sp_push_enabled(app, req, site_key, person_id);
}

void desk_ctl_spool_handle(desk_app *app, desk_ctl_state *ctl, const desk_ctl_spool_ctx *ctx) {
    uint8_t site_key[WORK_HASH_BYTES];
    core_str_t site = {ctx->req->site_name, ctx->req->site_len};
    uint32_t person_id = ctx->owner_uid > 0u ? ctx->owner_uid : 1u;
    if (!desk_sp_lookup_site_key(ctl, site, site_key)) {
        desk_sp_reject(ctl, ctx, "refused", "unknown_site");
        return;
    }
    if (desk_sp_already_stored(app, ctx->req, site_key)) {
        desk_sp_reject(ctl, ctx, desk_sp_success_name(ctx->req->kind), "already_applied");
        return;
    }
    if (desk_sp_blocked(app, ctl, ctx)) return;
    if (!desk_sp_push_request(app, ctx->req, site_key, person_id)) return;
    desk_sp_queue_pending(ctl, ctx, site_key, person_id);
}
