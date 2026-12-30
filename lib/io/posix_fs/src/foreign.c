#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/base/core/narrow.h"
#include "lib/io/posix_fs/foreign.h"
#include "lib/io/posix_fs/src/ops_at.h"

enum { POSIX_FS_FOREIGN_TRIES = 16 };

static int64_t posix_fs_foreign_result(int64_t result) {
    return result < 0 ? -(int64_t)errno : result;
}

static int64_t posix_fs_foreign_open(void *context, int32_t folder, const char *name) {
    (void)context;
    return posix_fs_foreign_result(openat(folder, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC));
}

static int64_t posix_fs_foreign_see(void *context, int32_t file, posix_fs_foreign_look *out_look) {
    struct stat status;
    (void)context;
    if (fstat(file, &status) != 0) {
        return -(int64_t)errno;
    }
    if (status.st_size < 0) {
        return -(int64_t)EIO;
    }
    out_look->size = (uint64_t)status.st_size;
    out_look->links = status.st_nlink;
    out_look->regular = S_ISREG(status.st_mode);
    return 0;
}

static int64_t posix_fs_foreign_take(void *context, int32_t file, void *bytes, size_t len) {
    (void)context;
    return posix_fs_foreign_result(read(file, bytes, len));
}

static int64_t posix_fs_foreign_end(void *context, int32_t file) {
    (void)context;
    return posix_fs_foreign_result(close(file));
}

const posix_fs_foreign_sys posix_fs_foreign_libc = {
    .open_file = posix_fs_foreign_open,
    .look = posix_fs_foreign_see,
    .read = posix_fs_foreign_take,
    .close = posix_fs_foreign_end,
};

static ports_foreign_err posix_fs_foreign_open_err(int64_t result) {
    if (result == -ENOENT) {
        return PORTS_FOREIGN_E_NOT_FOUND;
    }
    if (result == -ELOOP || result == -ENXIO) {
        return PORTS_FOREIGN_E_NOT_PLAIN;
    }
    return PORTS_FOREIGN_E_IO;
}

static int64_t posix_fs_foreign_read_some(const posix_fs_foreign *reader, int32_t file, ports_foreign_room *room, size_t size) {
    int64_t result = -EINTR;
    for (uint32_t attempt = 0u; attempt < POSIX_FS_FOREIGN_TRIES && result == -EINTR; attempt++) {
        result = reader->sys->read(reader->context, file, room->bytes + room->len, size - room->len);
    }
    return result;
}

static ports_foreign_err posix_fs_foreign_fill(const posix_fs_foreign *reader, int32_t file, ports_foreign_room *room, size_t size) {
    room->len = 0u;
    while (room->len < size) {
        int64_t result = posix_fs_foreign_read_some(reader, file, room, size);
        if (result <= 0 || (uint64_t)result > size - room->len) {
            room->len = 0u;
            return PORTS_FOREIGN_E_IO;
        }
        room->len += (size_t)result;
    }
    return PORTS_FOREIGN_OK;
}

static ports_foreign_err posix_fs_foreign_read_open(const posix_fs_foreign *reader, int32_t file, ports_foreign_room *room) {
    posix_fs_foreign_look look = {0};
    if (reader->sys->look(reader->context, file, &look) != 0) {
        return PORTS_FOREIGN_E_IO;
    }
    if (!look.regular || look.links != 1u) {
        return PORTS_FOREIGN_E_NOT_PLAIN;
    }
    if (look.size > room->cap) {
        return PORTS_FOREIGN_E_TOO_BIG;
    }
    return posix_fs_foreign_fill(reader, file, room, look.size);
}

static int64_t posix_fs_foreign_open_name(const posix_fs_foreign *reader, const char *name) {
    int64_t result = -EINTR;
    for (uint32_t attempt = 0u; attempt < POSIX_FS_FOREIGN_TRIES && result == -EINTR; attempt++) {
        result = reader->sys->open_file(reader->context, reader->folder->dir_fd, name);
    }
    return result > INT32_MAX ? -(int64_t)EIO : result;
}

static bool posix_fs_foreign_ready(const posix_fs_foreign *reader, const ports_foreign_room *room) {
    if (reader == NULL || reader->folder == NULL || reader->sys == NULL) {
        return false;
    }
    return room != NULL && (room->bytes != NULL || room->cap == 0u);
}

static ports_foreign_err posix_fs_foreign_read_file(const posix_fs_foreign *reader, int64_t file, ports_foreign_room *room) {
    int32_t fd = 0;
    if (file < 0) {
        return posix_fs_foreign_open_err(file);
    }
    if (!core_narrow_i32(file, &fd)) {
        return PORTS_FOREIGN_E_IO;
    }
    ports_foreign_err status = posix_fs_foreign_read_open(reader, fd, room);
    (void)reader->sys->close(reader->context, fd);
    return status;
}

static ports_foreign_err posix_fs_foreign_read_once(void *context, core_str_t name, ports_foreign_room *room) {
    const posix_fs_foreign *reader = context;
    char plain_name[PORTS_KFS_NAME_MAX + 1u];
    if (!posix_fs_foreign_ready(reader, room)) {
        return PORTS_FOREIGN_E_ARG;
    }
    room->len = 0u;
    ports_kfs_err_t named = posix_fs_gate_name(reader->folder, name, plain_name);
    if (named != PORTS_KFS_OK) {
        return named == PORTS_KFS_E_NAME ? PORTS_FOREIGN_E_ARG : PORTS_FOREIGN_E_IO;
    }
    return posix_fs_foreign_read_file(reader, posix_fs_foreign_open_name(reader, plain_name), room);
}

static const ports_foreign_ops posix_fs_foreign_ops = {.read_once = posix_fs_foreign_read_once};

ports_foreign posix_fs_foreign_port(posix_fs_foreign *reader) {
    return (ports_foreign){.ops = &posix_fs_foreign_ops, .context = reader};
}
