#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/work/run/run.h"

bool desk_ctl_format_clear_req(const desk_ctl_clear_req *req, core_buf_t *out) {
    char nonce_hex[DESK_CTL_NONCE_BYTES * 2u];
    if (req == NULL || out == NULL || req->version != 1u || req->req_time_us <= 0) return false;
    if (!desk_ctl_site_name_ok((core_str_t){req->site_name, req->site_len})) return false;
    desk_ctl_hex_lower(req->nonce, DESK_CTL_NONCE_BYTES, nonce_hex);
    core_buf_put_str(out, core_str_from_cstr("clear 1 "));
    core_buf_put_str(out, (core_str_t){req->site_name, req->site_len});
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, (uint64_t)req->req_time_us);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, (core_str_t){nonce_hex, sizeof nonce_hex});
    core_buf_put_char(out, '\n');
    return !core_buf_overflow(out) && core_buf_len(out) <= DESK_CTL_REQ_FILE_MAX;
}

static bool desk_sp_strip_line(core_str_t text, desk_ctl_span *out_line) {
    size_t len = text.len;
    if (text.ptr == NULL || len == 0u || len > DESK_CTL_REQ_FILE_MAX) return false;
    if (text.ptr[len - 1u] == '\n') len--;
    if (len == 0u) return false;
    for (size_t idx = 0u; idx < len; idx++) {
        unsigned char byte = (unsigned char)text.ptr[idx];
        if (byte < 0x20u || byte == 0x7fu) return false;
    }
    out_line->ptr = text.ptr;
    out_line->len = len;
    return true;
}

static bool desk_sp_check_req_toks(const desk_ctl_span toks[5], uint32_t *ver,
                                   int64_t *stamp, uint8_t nonce[DESK_CTL_NONCE_BYTES]) {
    if (toks[0].len != 5u || memcmp(toks[0].ptr, "clear", 5u) != 0) return false;
    if (!desk_ctl_parse_u32_span(toks[1], ver) || *ver != 1u) return false;
    if (!desk_ctl_site_name_ok((core_str_t){toks[2].ptr, toks[2].len})) return false;
    if (!desk_ctl_parse_i64_span(toks[3], stamp) || *stamp <= 0) return false;
    return desk_ctl_parse_hex_bytes(toks[4], nonce, DESK_CTL_NONCE_BYTES);
}

static bool desk_sp_split_req(core_str_t text, desk_ctl_span toks[5], desk_ctl_parse_err *err) {
    desk_ctl_span line;
    if (!desk_sp_strip_line(text, &line)) {
        desk_ctl_set_err(err, 1u, "bad_req_chars");
        return false;
    }
    for (uint32_t idx = 0u; idx < 5u; idx++) {
        if (!desk_ctl_take_token(&line, &toks[idx])) {
            desk_ctl_set_err(err, 1u, "bad_req_syntax");
            return false;
        }
    }
    if (line.len != 0u) {
        desk_ctl_set_err(err, 1u, "bad_req_fields");
        return false;
    }
    return true;
}

bool desk_ctl_parse_clear_req(core_str_t text, desk_ctl_clear_req *out, desk_ctl_parse_err *err) {
    desk_ctl_span toks[5];
    uint32_t ver = 0u;
    int64_t stamp = 0;
    if (out == NULL) return false;
    memset(out, 0, sizeof *out);
    if (!desk_sp_split_req(text, toks, err)) return false;
    if (!desk_sp_check_req_toks(toks, &ver, &stamp, out->nonce)) {
        desk_ctl_set_err(err, 1u, "bad_req_fields");
        return false;
    }
    out->version = ver;
    out->site_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(toks[2].len));
    memcpy(out->site_name, toks[2].ptr, toks[2].len);
    out->req_time_us = stamp;
    return true;
}

static bool desk_sp_make_file_name(int64_t time_us, const uint8_t nonce[DESK_CTL_NONCE_BYTES],
                                   core_buf_t *out) {
    static const char dec_digits[] = "0123456789";
    char digits[20];
    uint64_t val = (uint64_t)time_us;
    char hex[DESK_CTL_NONCE_BYTES * 2u];
    for (size_t idx = 20u; idx > 0u; idx--) {
        digits[idx - 1u] = dec_digits[val % 10u];
        val /= 10u;
    }
    desk_ctl_hex_lower(nonce, DESK_CTL_NONCE_BYTES, hex);
    core_buf_put_str(out, (core_str_t){digits, 20u});
    core_buf_put_char(out, '-');
    core_buf_put_str(out, (core_str_t){hex, sizeof hex});
    core_buf_put_str(out, core_str_from_cstr(".req"));
    return !core_buf_overflow(out) && core_buf_len(out) <= PORTS_KFS_NAME_MAX;
}

static bool desk_sp_fill_req(ports_wall_t wall, ports_random_t random,
                             core_str_t site_name, desk_ctl_clear_req *req) {
    ports_wall_time_t now = {0};
    memset(req, 0, sizeof *req);
    if (!desk_ctl_site_name_ok(site_name)) return false;
    if (wall.ops == NULL || wall.ops->now_utc(wall.ctx, &now) != PORTS_WALL_OK || now.sec <= 0) return false;
    if (random.ops == NULL || random.ops->fill(random.ctx, req->nonce, sizeof req->nonce) != PORTS_RANDOM_OK) {
        return false;
    }
    req->version = 1u;
    req->site_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(site_name.len));
    memcpy(req->site_name, site_name.ptr, site_name.len);
    req->req_time_us = now.sec * INT64_C(1000000) + (int64_t)now.ms * INT64_C(1000);
    return true;
}

bool desk_ctl_write_clear_req(ports_kfs_t spool_files, ports_wall_t wall, ports_random_t random,
                              core_str_t site_name) {
    desk_ctl_clear_req req;
    char body[DESK_CTL_REQ_FILE_MAX];
    char fname[PORTS_KFS_NAME_MAX + 1u];
    core_buf_t body_buf;
    core_buf_t name_buf;
    if (spool_files.ops == NULL || !desk_sp_fill_req(wall, random, site_name, &req)) return false;
    if (!core_buf_init(&body_buf, body, sizeof body) || !desk_ctl_format_clear_req(&req, &body_buf)) return false;
    if (!core_buf_init(&name_buf, fname, sizeof fname) ||
        !desk_sp_make_file_name(req.req_time_us, req.nonce, &name_buf)) {
        return false;
    }
    return spool_files.ops->replace(spool_files.ctx, core_buf_str(&name_buf),
                                    body, core_buf_len(&body_buf), 0600u) == PORTS_KFS_OK;
}

typedef struct desk_sp_scan_ctx {
    uint8_t site_key[WORK_HASH_BYTES];
    int64_t req_time_us;
    uint8_t found;
    uint8_t reserved[7];
} desk_sp_scan_ctx;

static bool desk_sp_visit_clear(void *context, const rawfile_record *record) {
    desk_sp_scan_ctx *scan = context;
    work_site_cleared cleared;
    if (record->type != RAWFILE_EVENT || record->head.kind != WORK_SITE_CLEARED) return true;
    if (record->head.len < sizeof cleared || record->payload == NULL) return true;
    memcpy(&cleared, record->payload, sizeof cleared);
    if (cleared.cleared_time_us == scan->req_time_us &&
        memcmp(cleared.site_key, scan->site_key, WORK_HASH_BYTES) == 0) {
        scan->found = 1u;
        return false;
    }
    return true;
}

static bool desk_sp_already_stored(desk_app *app, const uint8_t site_key[WORK_HASH_BYTES],
                                   int64_t req_time_us) {
    desk_sp_scan_ctx scan = {0};
    memcpy(scan.site_key, site_key, WORK_HASH_BYTES);
    scan.req_time_us = req_time_us;
    if (evhost_scan(&app->host, desk_sp_visit_clear, &scan) != EVHOST_OK) return false;
    return scan.found != 0u;
}

static void desk_sp_set_outcome(desk_ctl_state *ctl, core_str_t site,
                                const char *outcome, const char *reason) {
    size_t slen = site.len >= sizeof ctl->last_clear_site ? sizeof ctl->last_clear_site - 1u : site.len;
    memset(ctl->last_clear_site, 0, sizeof ctl->last_clear_site);
    if (site.ptr != NULL && slen > 0u) memcpy(ctl->last_clear_site, site.ptr, slen);
    memset(ctl->last_clear_outcome, 0, sizeof ctl->last_clear_outcome);
    if (outcome != NULL) {
        size_t olen = strlen(outcome);
        if (olen >= sizeof ctl->last_clear_outcome) olen = sizeof ctl->last_clear_outcome - 1u;
        memcpy(ctl->last_clear_outcome, outcome, olen);
    }
    desk_ctl_copy_reason(ctl->last_clear_reason, reason);
    ctl->status_dirty = 1u;
}

static bool desk_sp_is_ignored(const desk_ctl_state *ctl, core_str_t name,
                               const desk_ctl_stat_info *info) {
    for (uint32_t idx = 0u; idx < DESK_CTL_IGNORED_CAP; idx++) {
        const desk_ctl_ignored_entry *ent = &ctl->ignored[idx];
        if (ent->used != 0u && ent->name_len == name.len &&
            memcmp(ent->name, name.ptr, name.len) == 0 &&
            ent->mtime_sec == info->mtime_sec && ent->mtime_nsec == info->mtime_nsec) {
            return true;
        }
    }
    return false;
}

static void desk_sp_remember_ignored(desk_ctl_state *ctl, core_str_t name,
                                     const desk_ctl_stat_info *info) {
    uint64_t mod_slot = ctl->spool_ignored % DESK_CTL_IGNORED_CAP;
    uint32_t slot = desk_ctl_u32_from_size((size_t)mod_slot);
    desk_ctl_ignored_entry *ent = &ctl->ignored[slot];
    memset(ent, 0, sizeof *ent);
    ent->used = 1u;
    ent->name_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(name.len));
    ent->mtime_sec = info->mtime_sec;
    ent->mtime_nsec = info->mtime_nsec;
    memcpy(ent->name, name.ptr, name.len);
}

static void desk_sp_ignore_file(desk_ctl_state *ctl, core_str_t name,
                                const desk_ctl_stat_info *info, const char *reason) {
    if (ctl->spool_ignored < UINT64_MAX) ctl->spool_ignored++;
    desk_sp_set_outcome(ctl, core_str_from_cstr("none"), "ignored", reason);
    ports_kfs_err_t rem = ctl->spool_files.ops->remove(ctl->spool_files.ctx, name);
    if (rem != PORTS_KFS_OK && rem != PORTS_KFS_E_NOT_FOUND) {
        desk_sp_remember_ignored(ctl, name, info);
    }
}

static void desk_sp_lookup_site_key(const desk_ctl_state *ctl, core_str_t name,
                                    uint8_t out_key[WORK_HASH_BYTES]) {
    memset(out_key, 0, WORK_HASH_BYTES);
    for (uint32_t idx = 0u; idx < ctl->active_settings.site_count; idx++) {
        const desk_ctl_site_map *map = &ctl->active_settings.sites[idx];
        if (map->name_len == name.len && memcmp(map->name, name.ptr, name.len) == 0) {
            site_rest_site_key(map->site_id, out_key);
            return;
        }
    }
}

static void desk_sp_finish_pending(desk_app *app, desk_ctl_state *ctl) {
    core_str_t fname = {ctl->pending_clear.file_name, ctl->pending_clear.name_len};
    ports_kfs_err_t rem;
    if (ctl->pending_clear.refused_seen == 0u &&
        !desk_sp_already_stored(app, ctl->pending_clear.site_key, ctl->pending_clear.req_time_us)) {
        return;
    }
    rem = ctl->spool_files.ops->remove(ctl->spool_files.ctx, fname);
    if (rem == PORTS_KFS_OK || rem == PORTS_KFS_E_NOT_FOUND) {
        ctl->pending_clear.active = 0u;
        ctl->pending_clear.refused_seen = 0u;
        ctl->status_dirty = 1u;
    }
}

typedef struct desk_sp_ctx {
    core_str_t file_name;
    const desk_ctl_clear_req *req;
    uint32_t owner_uid;
} desk_sp_ctx;

static void desk_sp_queue_pending(desk_ctl_state *ctl, const desk_sp_ctx *ctx,
                                  const uint8_t site_key[WORK_HASH_BYTES], uint32_t person_id) {
    core_str_t sname = {ctx->req->site_name, ctx->req->site_len};
    memset(&ctl->pending_clear, 0, sizeof ctl->pending_clear);
    ctl->pending_clear.active = 1u;
    ctl->pending_clear.name_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(ctx->file_name.len));
    ctl->pending_clear.person_id = person_id;
    ctl->pending_clear.req_time_us = ctx->req->req_time_us;
    memcpy(ctl->pending_clear.site_key, site_key, WORK_HASH_BYTES);
    memcpy(ctl->pending_clear.file_name, ctx->file_name.ptr, ctx->file_name.len);
    memcpy(ctl->pending_clear.site_name, ctx->req->site_name, ctx->req->site_len);
    desk_sp_set_outcome(ctl, sname, "cleared", "none");
}

static bool desk_sp_reject(desk_ctl_state *ctl, const desk_sp_ctx *ctx,
                           const char *outcome, const char *reason) {
    core_str_t sname = {ctx->req->site_name, ctx->req->site_len};
    (void)ctl->spool_files.ops->remove(ctl->spool_files.ctx, ctx->file_name);
    desk_sp_set_outcome(ctl, sname, outcome, reason);
    return true;
}

static bool desk_sp_check_refused(desk_app *app, desk_ctl_state *ctl, const desk_sp_ctx *ctx,
                                  const uint8_t site_key[WORK_HASH_BYTES]) {
    const console_lock_state *con = desk_app_selector_state(app, app->sel_console, NULL);
    const run_state *run = desk_app_selector_state(app, app->sel_run, NULL);
    if (desk_sp_already_stored(app, site_key, ctx->req->req_time_us)) {
        return desk_sp_reject(ctl, ctx, "cleared", "already_applied");
    }
    if (con == NULL || !console_lock_work_allowed(con)) {
        return desk_sp_reject(ctl, ctx, "refused", "console_locked");
    }
    if (run != NULL && run_is_active(run)) {
        return desk_sp_reject(ctl, ctx, "refused", "run_active");
    }
    return false;
}

static void desk_sp_handle_valid(desk_app *app, desk_ctl_state *ctl, const desk_sp_ctx *ctx) {
    uint8_t site_key[WORK_HASH_BYTES];
    work_site_cleared cleared = {0};
    desk_sp_lookup_site_key(ctl, (core_str_t){ctx->req->site_name, ctx->req->site_len}, site_key);
    if (desk_sp_check_refused(app, ctl, ctx, site_key)) return;
    memcpy(cleared.site_key, site_key, WORK_HASH_BYTES);
    cleared.cleared_time_us = ctx->req->req_time_us;
    cleared.person_id = ctx->owner_uid > 0u ? ctx->owner_uid : 1u;
    cleared.stop_reason = WORK_STOP_NONE;
    if (desk_app_push_input(app, WORK_SITE_CLEARED, &cleared, sizeof cleared) != DESK_APP_OK) return;
    desk_sp_queue_pending(ctl, ctx, site_key, cleared.person_id);
}

void desk_ctl_finish_spool(desk_app *app, desk_ctl_state *ctl) {
    if (app == NULL || ctl == NULL || ctl->has_spool == 0u || ctl->pending_clear.active == 0u) return;
    desk_sp_finish_pending(app, ctl);
}

static const char *desk_sp_stat_reason(desk_ctl_stat_rc stat_rc, const desk_ctl_stat_info *info,
                                       uint32_t owner_uid) {
    if (stat_rc != DESK_CTL_STAT_REGULAR) return "bad_file_type";
    if (info->owner_uid != owner_uid) return "bad_owner";
    if ((info->mode & 0022u) != 0u) return "bad_mode";
    return NULL;
}

static bool desk_sp_read_and_handle(desk_app *app, desk_ctl_state *ctl,
                                    core_str_t fname, const desk_ctl_stat_info *info) {
    size_t got = 0u;
    desk_ctl_clear_req req;
    desk_sp_ctx ctx;
    if (ctl->spool_files.ops->read_all(ctl->spool_files.ctx, fname, ctl->file_buf,
                                       DESK_CTL_REQ_FILE_MAX, &got) != PORTS_KFS_OK) {
        desk_sp_ignore_file(ctl, fname, info, "bad_file_read");
        return true;
    }
    if (!desk_ctl_parse_clear_req((core_str_t){(const char *)ctl->file_buf, got}, &req, NULL)) {
        desk_sp_ignore_file(ctl, fname, info, "bad_request");
        return true;
    }
    ctx = (desk_sp_ctx){.file_name = fname, .req = &req, .owner_uid = info->owner_uid};
    desk_sp_handle_valid(app, ctl, &ctx);
    return true;
}

static bool desk_sp_try_entry(desk_app *app, desk_ctl_state *ctl, const ports_kfs_dirent_t *ent) {
    core_str_t fname = {ent->name, ent->name_len};
    desk_ctl_stat_info info = {0};
    desk_ctl_stat_rc stat_rc;
    const char *bad;
    if (!desk_ctl_join_path(core_str_from_cstr(ctl->spool_dir_path), fname, ctl->path_scratch)) return false;
    stat_rc = ctl->stat_port.ops->probe(ctl->stat_port.context, ctl->path_scratch, &info);
    if (stat_rc == DESK_CTL_STAT_MISSING || desk_sp_is_ignored(ctl, fname, &info)) return false;
    bad = desk_sp_stat_reason(stat_rc, &info, ctl->owner_uid);
    if (bad != NULL) {
        desk_sp_ignore_file(ctl, fname, &info, bad);
        return true;
    }
    return desk_sp_read_and_handle(app, ctl, fname, &info);
}

static bool desk_sp_dir_ok(desk_ctl_state *ctl) {
    desk_ctl_stat_info dir_info = {0};
    if (ctl->stat_port.ops->probe(ctl->stat_port.context, ctl->spool_dir_path, &dir_info) != DESK_CTL_STAT_DIR ||
        !desk_ctl_dir_owner_mode_ok(&dir_info, ctl->owner_uid)) {
        desk_sp_set_outcome(ctl, core_str_from_cstr("none"), "ignored", "bad_spool_dir");
        return false;
    }
    return true;
}

void desk_ctl_process_spool(desk_app *app, desk_ctl_state *ctl) {
    uint32_t count = 0u;
    bool more = false;
    if (app == NULL || ctl == NULL || ctl->has_spool == 0u || ctl->stat_port.ops == NULL) return;
    if (ctl->pending_clear.active != 0u) { desk_sp_finish_pending(app, ctl); return; }
    if (!desk_sp_dir_ok(ctl)) return;
    if (ctl->spool_files.ops->list(ctl->spool_files.ctx, core_str_from_cstr(""),
                                   ctl->spool_list, DESK_CTL_SPOOL_LIST_CAP, &count, &more) != PORTS_KFS_OK) {
        return;
    }
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (desk_sp_try_entry(app, ctl, &ctl->spool_list[idx])) return;
    }
}
