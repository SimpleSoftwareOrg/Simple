#include <errno.h>
#include <string.h>
#include <sys/stat.h>

#include "apps/desk/root/desk_root.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { FILE_KIND = 0170000, FILE_KIND_SOCKET = 0140000, FILE_MODE = 07777, FILE_RIGHTS_OF_OTHERS = 0007 };

static desk_ctl_stat_rc desk_root_map_lstat(posix_fs_lstat_rc status) {
    if (status == POSIX_FS_LSTAT_MISSING) return DESK_CTL_STAT_MISSING;
    if (status == POSIX_FS_LSTAT_REGULAR) return DESK_CTL_STAT_REGULAR;
    if (status == POSIX_FS_LSTAT_SYMLINK) return DESK_CTL_STAT_SYMLINK;
    if (status == POSIX_FS_LSTAT_PERM) return DESK_CTL_STAT_PERM;
    return DESK_CTL_STAT_IO;
}

static desk_ctl_stat_rc desk_root_stat_errno(int32_t err) {
    if (err == ENOENT) return DESK_CTL_STAT_MISSING;
    if (err == EACCES) return DESK_CTL_STAT_PERM;
    if (err == EPERM) return DESK_CTL_STAT_PERM;
    return DESK_CTL_STAT_IO;
}

static desk_ctl_stat_rc desk_root_stat_entry(const char *path, desk_ctl_stat_info *out_info) {
    struct stat info;
    bool socket_entry;
    if (stat(path, &info) != 0) return desk_root_stat_errno(errno);
    socket_entry = (info.st_mode & FILE_KIND) == FILE_KIND_SOCKET;
    if (!S_ISDIR(info.st_mode) && !S_ISREG(info.st_mode) && !socket_entry) {
        return DESK_CTL_STAT_NOT_REGULAR;
    }
    out_info->owner_uid = (uint32_t)info.st_uid;
    out_info->mode = (uint32_t)(info.st_mode & FILE_MODE);
    out_info->mtime_sec = (int64_t)info.st_mtime;
    out_info->size = info.st_size >= 0 ? (uint64_t)info.st_size : 0u;
    if (S_ISDIR(info.st_mode)) return DESK_CTL_STAT_DIR;
    if (socket_entry) return DESK_CTL_STAT_SOCKET;
    return DESK_CTL_STAT_REGULAR;
}

static desk_ctl_stat_rc desk_root_stat_probe(void *context, const char *path,
                                             desk_ctl_stat_info *out_info) {
    posix_fs_lstat_info linfo;
    posix_fs_lstat_rc status;
    (void)context;
    if (out_info == NULL || path == NULL || path[0] == '\0') return DESK_CTL_STAT_IO;
    memset(out_info, 0, sizeof *out_info);
    status = posix_fs_lstat(path, &linfo);
    if (status == POSIX_FS_LSTAT_REGULAR || status == POSIX_FS_LSTAT_NOT_REGULAR) {
        return desk_root_stat_entry(path, out_info);
    }
    return desk_root_map_lstat(status);
}

static const desk_ctl_stat_ops desk_root_stat_ops = {.probe = desk_root_stat_probe};

desk_ctl_stat_port desk_root_stat_port(void) {
    return (desk_ctl_stat_port){.ops = &desk_root_stat_ops, .context = NULL};
}

static desk_ctl_stat_rc desk_root_probe_path(const desk_ctl_stat_port *port, core_str_t path,
                                              desk_ctl_stat_info *out_info) {
    char zpath[DESK_ROOT_PATH_MAX + 1u];
    if (port == NULL || port->ops == NULL || port->ops->probe == NULL ||
        path.ptr == NULL || path.len == 0u || path.len > DESK_ROOT_PATH_MAX) {
        return DESK_CTL_STAT_IO;
    }
    memcpy(zpath, path.ptr, path.len);
    zpath[path.len] = '\0';
    return port->ops->probe(port->context, zpath, out_info);
}

static const char *desk_root_socket_reason(desk_ctl_stat_rc kind, uint32_t mode) {
    if (kind == DESK_CTL_STAT_MISSING) return NULL;
    if (kind == DESK_CTL_STAT_SYMLINK) return "socket symlink";
    if (kind != DESK_CTL_STAT_SOCKET) return "socket not a socket";
    if ((mode & FILE_RIGHTS_OF_OTHERS) != 0u) return "socket open to others";
    return NULL;
}

static const char *desk_root_lock_reason(desk_ctl_stat_rc kind, uint32_t mode) {
    if (kind == DESK_CTL_STAT_MISSING) return NULL;
    if (kind == DESK_CTL_STAT_SYMLINK) return "lock symlink";
    if (kind != DESK_CTL_STAT_REGULAR) return "lock not a regular file";
    if ((mode & FILE_RIGHTS_OF_OTHERS) != 0u) return "lock open to others";
    return NULL;
}

static const char *desk_root_check_socket(const desk_root_world *world, core_str_t path) {
    desk_ctl_stat_info info;
    desk_ctl_stat_rc kind;
    memset(&info, 0, sizeof info);
    kind = desk_root_probe_path(&world->ctl_stat, path, &info);
    return desk_root_socket_reason(kind, info.mode);
}

static const char *desk_root_check_lock(const desk_root_world *world, core_str_t path) {
    desk_ctl_stat_info info;
    desk_ctl_stat_rc kind;
    memset(&info, 0, sizeof info);
    kind = desk_root_probe_path(&world->ctl_stat, path, &info);
    return desk_root_lock_reason(kind, info.mode);
}

static void desk_root_mode_say(desk_root_world *world, const char *reason) {
    char line[96];
    core_buf_t buf;
    if (world == NULL || world->ops == NULL || world->ops->say == NULL || reason == NULL) return;
    if (!core_buf_init(&buf, line, sizeof line)) return;
    core_buf_put_str(&buf, core_str_from_cstr("desk_worker: "));
    core_buf_put_str(&buf, core_str_from_cstr(reason));
    if (core_buf_overflow(&buf)) return;
    world->ops->say(world->context, true, core_buf_str(&buf));
}

int32_t desk_root_check_modes(desk_root_world *world, const desk_root_settings *settings) {
    const char *reason;
    if (world == NULL || settings == NULL) return DESK_ROOT_EXIT_FAILED;
    reason = desk_root_check_socket(world, settings->socket_path);
    if (reason != NULL) {
        desk_root_mode_say(world, reason);
        return DESK_ROOT_EXIT_FAILED;
    }
    reason = desk_root_check_lock(world, settings->lock_path);
    if (reason != NULL) {
        desk_root_mode_say(world, reason);
        return DESK_ROOT_EXIT_FAILED;
    }
    return DESK_ROOT_EXIT_OK;
}
