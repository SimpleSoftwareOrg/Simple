#include <string.h>

#include "apps/desk/ctl_spool/desk_ctl_spool.h"

static void desk_sp_set_ignored_outcome(desk_ctl_state *ctl, const char *reason) {
    memset(ctl->last_control_site, 0, sizeof ctl->last_control_site);
    memcpy(ctl->last_control_site, "none", sizeof "none");
    memset(ctl->last_control_command, 0, sizeof ctl->last_control_command);
    memcpy(ctl->last_control_command, "unknown", sizeof "unknown");
    memset(ctl->last_control_outcome, 0, sizeof ctl->last_control_outcome);
    memcpy(ctl->last_control_outcome, "ignored", sizeof "ignored");
    desk_ctl_copy_reason(ctl->last_control_reason, reason);
    ctl->status_dirty = 1u;
}

static bool desk_sp_is_ignored(const desk_ctl_state *ctl, core_str_t name,
                               const desk_ctl_stat_info *info) {
    for (uint32_t index = 0u; index < DESK_CTL_IGNORED_CAP; index++) {
        const desk_ctl_ignored_entry *entry = &ctl->ignored[index];
        if (entry->used != 0u && entry->name_len == name.len &&
            memcmp(entry->name, name.ptr, name.len) == 0 &&
            entry->mtime_sec == info->mtime_sec && entry->mtime_nsec == info->mtime_nsec) {
            return true;
        }
    }
    return false;
}

static void desk_sp_remember_ignored(desk_ctl_state *ctl, core_str_t name,
                                     const desk_ctl_stat_info *info) {
    uint64_t mod_slot = ctl->spool_ignored % DESK_CTL_IGNORED_CAP;
    uint32_t slot = desk_ctl_u32_from_size((size_t)mod_slot);
    desk_ctl_ignored_entry *entry = &ctl->ignored[slot];
    memset(entry, 0, sizeof *entry);
    entry->used = 1u;
    entry->name_len = desk_ctl_u8_from_u32(desk_ctl_u32_from_size(name.len));
    entry->mtime_sec = info->mtime_sec;
    entry->mtime_nsec = info->mtime_nsec;
    memcpy(entry->name, name.ptr, name.len);
}

static void desk_sp_ignore_file(desk_ctl_state *ctl, core_str_t name,
                                const desk_ctl_stat_info *info, const char *reason) {
    ports_kfs_err_t rem;
    if (ctl->spool_ignored < UINT64_MAX) ctl->spool_ignored++;
    desk_sp_set_ignored_outcome(ctl, reason);
    rem = ctl->spool_files.ops->remove(ctl->spool_files.ctx, name);
    if (rem != PORTS_KFS_OK && rem != PORTS_KFS_E_NOT_FOUND) {
        desk_sp_remember_ignored(ctl, name, info);
    }
}

void desk_ctl_finish_spool(desk_app *app, desk_ctl_state *ctl) {
    if (app == NULL || ctl == NULL || ctl->has_spool == 0u || ctl->pending_clear.active == 0u) return;
    desk_ctl_spool_finish_pending(app, ctl);
}

static const char *desk_sp_stat_reason(desk_ctl_stat_rc stat_rc, const desk_ctl_stat_info *info,
                                       uint32_t owner_uid) {
    if (stat_rc != DESK_CTL_STAT_REGULAR) return "bad_file_type";
    if (info->owner_uid != owner_uid) return "bad_owner";
    if ((info->mode & DESK_CTL_FILE_WRITE_BY_GROUP_OR_OTHERS) != 0u) return "bad_mode";
    return NULL;
}

static bool desk_sp_read_and_handle(desk_app *app, desk_ctl_state *ctl,
                                    core_str_t fname, const desk_ctl_stat_info *info) {
    size_t got = 0u;
    desk_ctl_clear_req req;
    desk_ctl_spool_ctx ctx;
    if (ctl->spool_files.ops->read_all(ctl->spool_files.ctx, fname, ctl->file_buf,
                                       DESK_CTL_REQ_FILE_MAX, &got) != PORTS_KFS_OK) {
        desk_sp_ignore_file(ctl, fname, info, "bad_file_read");
        return true;
    }
    if (!desk_ctl_parse_request((core_str_t){(const char *)ctl->file_buf, got}, &req, NULL)) {
        desk_sp_ignore_file(ctl, fname, info, "bad_request");
        return true;
    }
    ctx = (desk_ctl_spool_ctx){.file_name = fname, .req = &req, .owner_uid = info->owner_uid};
    desk_ctl_spool_handle(app, ctl, &ctx);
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
        desk_sp_set_ignored_outcome(ctl, "bad_spool_dir");
        return false;
    }
    return true;
}

void desk_ctl_process_spool(desk_app *app, desk_ctl_state *ctl) {
    uint32_t count = 0u;
    bool more = false;
    if (app == NULL || ctl == NULL || ctl->has_spool == 0u || ctl->stat_port.ops == NULL) return;
    if (ctl->pending_clear.active != 0u) { desk_ctl_spool_finish_pending(app, ctl); return; }
    if (!desk_sp_dir_ok(ctl)) return;
    if (ctl->spool_files.ops->list(ctl->spool_files.ctx, core_str_from_cstr(""),
                                   ctl->spool_list, DESK_CTL_SPOOL_LIST_CAP, &count, &more) != PORTS_KFS_OK) {
        return;
    }
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (desk_sp_try_entry(app, ctl, &ctl->spool_list[idx])) return;
    }
}
