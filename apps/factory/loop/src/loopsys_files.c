#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/src/loopsys_parts.h"
#include "lib/fmt/kernkeys/kernkeys.h"

enum { LOOPSYS_FOLDER_MODE = 0700, LOOPSYS_MEMORY_BYTES = 16384, LOOPSYS_GIGA = 1073741824, LOOPSYS_KILO_GIGA = 1048576 };

static bool loopsys_path(loopsys *system, core_str_t path) {
    return path.len > 0 && memchr(path.ptr, '\0', path.len) == NULL && looptext_copy(system->path, sizeof system->path, path);
}

static int32_t loopsys_open_file(const loopsys *system, posix_fs_open_kind_t kind) {
    return loopsys_narrow(posix_fs_sys_libc.openat(NULL, system->here, system->path, kind));
}

static bool loopsys_read_from(int32_t file, core_buf_t *into) {
    char piece[LOOPCOMMAND_WORDS];
    ssize_t length = read(file, piece, sizeof piece);
    while (length > 0) {
        core_buf_put(into, piece, (size_t)length);
        length = read(file, piece, sizeof piece);
    }
    return length == 0 && !core_buf_overflow(into);
}

bool loopsys_read(void *context, core_str_t path, core_buf_t *into) {
    loopsys *system = context;
    int32_t file;
    bool good;
    if (!loopsys_path(system, path)) return false;
    file = loopsys_open_file(system, POSIX_FS_OPEN_READ);
    if (file < 0) return false;
    good = loopsys_read_from(file, into);
    (void)close(file);
    return good;
}

static bool loopsys_make_folder(const char *path) {
    return mkdir(path, LOOPSYS_FOLDER_MODE) == 0 || errno == EEXIST;
}

static bool loopsys_make_above(char *path) {
    for (size_t place = 1; path[place] != '\0'; place++) {
        bool good;
        if (path[place] != '/') continue;
        path[place] = '\0';
        good = loopsys_make_folder(path);
        path[place] = '/';
        if (!good) return false;
    }
    return true;
}

bool loopsys_make(void *context, core_str_t path) {
    loopsys *system = context;
    return loopsys_path(system, path) && loopsys_make_above(system->path) && loopsys_make_folder(system->path);
}

static bool loopsys_write_all(int32_t file, core_str_t bytes) {
    while (bytes.len > 0) {
        const ssize_t length = write(file, bytes.ptr, bytes.len);
        if (length <= 0 && errno != EINTR) return false;
        if (length > 0) bytes = looptext_rest(bytes, (size_t)length);
    }
    return true;
}

bool loopsys_lay(void *context, core_str_t path, core_str_t bytes) {
    loopsys *system = context;
    int32_t file;
    bool good;
    if (!loopsys_path(system, path) || !loopsys_make_above(system->path)) return false;
    (void)posix_fs_sys_libc.unlinkat(NULL, system->here, system->path);
    file = loopsys_open_file(system, POSIX_FS_OPEN_TEMP);
    if (file < 0) return false;
    good = loopsys_write_all(file, bytes);
    return close(file) == 0 && good;
}

bool loopsys_open_folder(void *context, core_str_t path, ports_kfs_t *files) {
    loopsys *system = context;
    if (!loopsys_path(system, path)) return false;
    if (system->folder_open) posix_fs_close(&system->folder);
    system->folder_open = posix_fs_open(&system->folder, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){system->path, LOOPSYS_FOLDER_MODE}) == PORTS_KFS_OK;
    if (system->folder_open) *files = posix_fs_port(&system->folder);
    return system->folder_open;
}

static bool loopsys_in_home(const loopsys *system, char *into, const char *name) {
    core_buf_t path;
    core_buf_start(&path, into, LOOPSYS_PATH_BYTES);
    looptext_put(&path, system->home_path);
    core_buf_put_char(&path, '/');
    looptext_put(&path, name);
    return !core_buf_overflow(&path);
}

bool loopsys_move(void *context, const char *from, const char *into) {
    loopsys *system = context;
    if (!loopsys_in_home(system, system->path, from) || !loopsys_in_home(system, system->other, into)) return false;
    return rename(system->path, system->other) == 0;
}

bool loopsys_say(void *context, core_str_t text) {
    (void)context;
    return loopsys_write_all(STDOUT_FILENO, text);
}

static bool loopsys_memory(loopsys *system, int64_t *memory_gb) {
    core_buf_t into;
    uint64_t kilobytes = 0;
    core_buf_start(&into, system->err_text, LOOPSYS_MEMORY_BYTES);
    if (!loopsys_read(system, core_str_from_cstr("/proc/meminfo"), &into)) return false;
    if (!kernkeys_find(core_buf_str(&into), core_str_from_cstr("MemAvailable"), &kilobytes)) return false;
    *memory_gb = (int64_t)(kilobytes / LOOPSYS_KILO_GIGA);
    return true;
}

bool loopsys_room(void *context, core_str_t disk, loopworld_room *room) {
    loopsys *system = context;
    struct statvfs space;
    if (!loopsys_path(system, disk) || statvfs(system->path, &space) != 0) return false;
    room->disk_gb = (int64_t)(space.f_bavail * space.f_frsize / LOOPSYS_GIGA);
    return loopsys_memory(system, &room->memory_gb);
}
