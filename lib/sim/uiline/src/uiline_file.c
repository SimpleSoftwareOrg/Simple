#include <errno.h>
#include <string.h>

#include "lib/sim/uiline/src/uiline_internal.h"

static uint32_t place_of(const uiline *line, const char *path) {
    uint32_t place = 0;
    if (path == NULL) return UILINE_FILES;
    while (place < UILINE_FILES) {
        const uiline_file *file = &line->files[place];
        if (file->kind != UILINE_NO_FILE && strcmp(file->path, path) == 0) break;
        place++;
    }
    return place;
}

const uiline_file *uiline_file_of(const uiline *line, const char *path) {
    uint32_t place = line == NULL ? UILINE_FILES : place_of(line, path);
    return place < UILINE_FILES ? &line->files[place] : NULL;
}

static uiline_file *find(uiline *line, const char *path) {
    uint32_t place = place_of(line, path);
    return place < UILINE_FILES ? &line->files[place] : NULL;
}

static bool path_fits(const char *path) {
    return path != NULL && path[0] != '\0' && strlen(path) <= PUNIX_PATH_MAX;
}

static void name_it(uiline_file *file, const char *path) {
    memcpy(file->path, path, strlen(path) + 1u);
}

static int64_t create(uiline *line, const char *path, const uiline_file *made) {
    if (!path_fits(path)) return -(int64_t)ENAMETOOLONG;
    for (uint32_t place = 0; place < UILINE_FILES; place++) {
        uiline_file *file = &line->files[place];
        if (file->kind != UILINE_NO_FILE) continue;
        *file = *made;
        name_it(file, path);
        return 0;
    }
    return -(int64_t)ENOSPC;
}

bool uiline_listens(const uiline *line, const uiline_file *file) {
    if (file == NULL || file->kind != UILINE_SOCKET || file->sock >= UILINE_SOCKS) return false;
    return line->socks[file->sock].listening;
}

int64_t uiline_sys_bind(void *context, int32_t handle, const char *path) {
    uiline *line = context;
    uiline_file made = {.kind = UILINE_SOCKET};
    if (uiline_sock_at(line, handle, &made.sock) == NULL) return -(int64_t)EBADF;
    if (find(line, path) != NULL) return -(int64_t)EADDRINUSE;
    return create(line, path, &made);
}

int64_t uiline_sys_connect(void *context, int32_t handle, const char *path) {
    uiline *line = context;
    const uiline_file *file = uiline_file_of(line, path);
    uint32_t place = 0;
    if (uiline_sock_at(line, handle, &place) == NULL) return -(int64_t)EBADF;
    if (file == NULL) return -(int64_t)ENOENT;
    return uiline_listens(line, file) ? 0 : -(int64_t)ECONNREFUSED;
}

int64_t uiline_sys_lstat(void *context, const char *path) {
    const uiline_file *file = uiline_file_of(context, path);
    if (file == NULL) return -(int64_t)ENOENT;
    return file->kind == UILINE_SOCKET ? PUNIX_KIND_SOCK : PUNIX_KIND_OTHER;
}

int64_t uiline_sys_mkdir(void *context, const char *path) {
    uiline_file made = {.kind = UILINE_DIR, .sock = UILINE_DEAD_SOCK};
    if (find(context, path) != NULL) return -(int64_t)EEXIST;
    return create(context, path, &made);
}

int64_t uiline_sys_chmod(void *context, const char *path, uint32_t mode) {
    uiline_file *file = find(context, path);
    if (file == NULL) return -(int64_t)ENOENT;
    file->mode = mode;
    return 0;
}

int64_t uiline_sys_rename(void *context, const char *old_path, const char *new_path) {
    uiline_file *file = find(context, old_path);
    if (file == NULL) return -(int64_t)ENOENT;
    if (find(context, new_path) != NULL) return -(int64_t)EEXIST;
    if (!path_fits(new_path)) return -(int64_t)ENAMETOOLONG;
    name_it(file, new_path);
    return 0;
}

int64_t uiline_sys_move(void *context, const char *old_path, const char *new_path) {
    const uiline_file *file = find(context, old_path);
    uiline_file *target = find(context, new_path);
    if (file == NULL) return -(int64_t)ENOENT;
    if (target == file) return 0;
    if (target != NULL) target->kind = UILINE_NO_FILE;
    return uiline_sys_rename(context, old_path, new_path);
}

static int64_t erase(uiline *line, const char *path, uiline_kind kind) {
    uiline_file *file = find(line, path);
    if (file == NULL) return -(int64_t)ENOENT;
    if (file->kind != kind) return kind == UILINE_DIR ? -(int64_t)ENOTDIR : -(int64_t)EISDIR;
    file->kind = UILINE_NO_FILE;
    return 0;
}

int64_t uiline_sys_unlink(void *context, const char *path) {
    return erase(context, path, UILINE_SOCKET);
}

int64_t uiline_sys_rmdir(void *context, const char *path) {
    return erase(context, path, UILINE_DIR);
}
