#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/io/posix_fs/foreign.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/guard/guard.h"

enum { NAME_BYTES = 256 };

static const posix_fs_foreign_sys *const system_calls = &posix_fs_foreign_libc;

static bool good_name(core_str_t name) {
    if (name.len == 0 || name.len >= NAME_BYTES || memchr(name.ptr, '\0', name.len) != NULL) return false;
    return !core_str_eq(name, core_str_from_cstr(".")) && !core_str_eq(name, core_str_from_cstr(".."));
}

static int64_t open_name(int64_t folder, core_str_t part) {
    char name[NAME_BYTES];
    if (!good_name(part)) return -ENOENT;
    memcpy(name, part.ptr, part.len);
    name[part.len] = '\0';
    return system_calls->open_file(NULL, folder & INT32_MAX, name);
}

static int64_t open_next(int64_t root, int64_t folder, core_str_t part) {
    const int64_t opened = open_name(folder, part);
    if (folder != root) guard_folder_close(folder);
    return opened;
}

static guard_state state_of(int64_t error, bool on_the_way) {
    if (error == -ENOENT || error == -ENOTDIR) return GUARD_MISSING;
    if (error == -ELOOP) return on_the_way ? GUARD_MISSING : GUARD_NOT_PLAIN;
    return error == -ENXIO ? GUARD_NOT_PLAIN : GUARD_NOT_READ;
}

static bool fill(int64_t opened, guard_file *file) {
    int64_t got = 1;
    while (got > 0 && file->size < sizeof file->bytes) {
        got = system_calls->read(NULL, opened & INT32_MAX, file->bytes + file->size, sizeof file->bytes - file->size);
        if (got > 0) file->size += (size_t)got;
    }
    return got >= 0;
}

static guard_state take(int64_t opened, guard_file *file) {
    posix_fs_foreign_look about;
    if (system_calls->look(NULL, opened & INT32_MAX, &about) != 0) return GUARD_NOT_READ;
    if (!about.regular) return GUARD_NOT_PLAIN;
    if (!fill(opened, file)) return GUARD_NOT_READ;
    return file->size > GUARD_FILE_BYTES ? GUARD_TOO_LARGE : GUARD_PLAIN;
}

static guard_state read_below(void *context, core_str_t path, guard_file *file) {
    const int64_t root = *(const int64_t *)context;
    const core_str_t slash = {"/", 1};
    int64_t opened = root;
    core_str_t part;
    guard_state state;
    while (core_str_split_once(path, slash, &part, &path)) {
        opened = open_next(root, opened, part);
        if (opened < 0) return state_of(opened, true);
    }
    opened = open_next(root, opened, part);
    if (opened < 0) return state_of(opened, false);
    state = take(opened, file);
    guard_folder_close(opened);
    return state;
}

int64_t guard_folder_open(const char *path) {
    return posix_fs_sys_libc.open_dir(NULL, path);
}

void guard_folder_close(int64_t opened) {
    if (opened >= 0) (void)system_calls->close(NULL, opened & INT32_MAX);
}

guard_tree guard_folder(int64_t *opened) {
    return (guard_tree){.context = opened, .read = read_below};
}
