#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "lib/io/posix_fs/own_file.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/design/stub/src/designstub_internal.h"

static int fail_fs(designstub_error *error, const char *path, const char *rule, const char *text) {
    designstub_set_error(error, (designstub_place){core_str_from_cstr(path), 0u}, (designstub_msg){rule, text});
    return 2;
}

static bool scan_empty(void *iter, const char *out_dir, designstub_error *error) {
    char name[POSIX_FS_NAME_BUF];
    for (;;) {
        int64_t step = posix_fs_sys_libc.dir_next(NULL, iter, name);
        if (step == -EINTR) continue;
        if (step == 0) return true;
        if (step < 0) {
            (void)fail_fs(error, out_dir, "bad_out", "failed to read output folder to its end");
            return false;
        }
        if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0) {
            (void)fail_fs(error, out_dir, "out_not_empty", "output folder is not empty");
            return false;
        }
    }
}

static bool dir_is_empty(int dir_fd, const char *out_dir, designstub_error *error) {
    void *iter = NULL;
    int64_t started = posix_fs_sys_libc.dir_begin(NULL, dir_fd, &iter);
    if (started < 0) {
        (void)fail_fs(error, out_dir, "bad_out", "cannot list output folder");
        return false;
    }
    bool empty = scan_empty(iter, out_dir, error);
    posix_fs_sys_libc.dir_end(NULL, iter);
    return empty;
}

static bool write_all(int file_fd, core_str_t data) {
    size_t done = 0u;
    while (done < data.len) {
        int64_t step = posix_fs_sys_libc.write(NULL, file_fd, data.ptr + done, data.len - done);
        if (step == -EINTR) continue;
        if (step <= 0) return false;
        done += (size_t)step;
    }
    return true;
}

static bool ensure_subdir(const char *proc_path, const char *name, designstub_error *error) {
    int64_t made = posix_fs_sys_libc.mkdir(NULL, proc_path, 0755u);
    if (made < 0 && made != -EEXIST) {
        (void)fail_fs(error, name, "write_failed", "cannot create output subfolder");
        return false;
    }
    posix_fs_lstat_info info;
    if (posix_fs_lstat(proc_path, &info) != POSIX_FS_LSTAT_NOT_REGULAR) {
        (void)fail_fs(error, name, "symlink_refused", "output subfolder is a link or not a folder");
        return false;
    }
    return true;
}

static int open_subdir(int parent_fd, const char *name, designstub_error *error) {
    char proc_path[DESIGNSTUB_MAX_FOLDER + 32u];
    int written = snprintf(proc_path, sizeof proc_path, "/proc/self/fd/%d/%s", parent_fd, name);
    if (written <= 0 || (size_t)written >= sizeof proc_path) {
        (void)fail_fs(error, name, "bad_path", "output subfolder path is too long");
        return -1;
    }
    if (!ensure_subdir(proc_path, name, error)) return -1;
    int64_t next_fd = posix_fs_sys_libc.open_dir(NULL, proc_path);
    if (next_fd < 0) {
        (void)fail_fs(error, name, "symlink_refused", "cannot open output subfolder");
        return -1;
    }
    return (int)next_fd;
}

static int step_subdir(int current, const char *cursor, size_t part_len, designstub_error *error) {
    char part_buf[DESIGNSTUB_MAX_FOLDER + 1u];
    if (part_len >= sizeof part_buf) {
        (void)posix_fs_sys_libc.close(NULL, current);
        (void)fail_fs(error, cursor, "bad_path", "output path part is too long");
        return -1;
    }
    memcpy(part_buf, cursor, part_len);
    part_buf[part_len] = '\0';
    int next_fd = open_subdir(current, part_buf, error);
    (void)posix_fs_sys_libc.close(NULL, current);
    return next_fd;
}

static int dup_root(int root_fd) {
    char proc_path[32];
    int written = snprintf(proc_path, sizeof proc_path, "/proc/self/fd/%d", root_fd);
    if (written <= 0 || (size_t)written >= sizeof proc_path) return -1;
    int64_t copy_fd = posix_fs_sys_libc.open_dir(NULL, proc_path);
    return copy_fd < 0 ? -1 : (int)copy_fd;
}

static int descend_parent(int root_fd, const char *rel_path, const char **out_leaf, designstub_error *error) {
    const char *cursor = rel_path;
    int current = dup_root(root_fd);
    if (current < 0) return -1;
    const char *slash = strchr(cursor, '/');
    while (slash != NULL) {
        current = step_subdir(current, cursor, (size_t)(slash - cursor), error);
        if (current < 0) return -1;
        cursor = slash + 1;
        slash = strchr(cursor, '/');
    }
    *out_leaf = cursor;
    return current;
}

static int write_leaf(int parent_fd, const char *leaf, core_str_t data, designstub_error *error) {
    posix_fs_sys_t own = posix_fs_own_sys();
    int64_t file_fd = own.openat(NULL, parent_fd, leaf, POSIX_FS_OPEN_TEMP);
    if (file_fd < 0) return fail_fs(error, leaf, "symlink_refused", "refused to create output file or follow link");
    bool wrote = write_all((int)file_fd, data);
    if (posix_fs_sys_libc.close(NULL, (int)file_fd) < 0) wrote = false;
    if (!wrote) return fail_fs(error, leaf, "write_failed", "cannot write output file");
    return 0;
}

int designstub_write_path(int root_fd, const char *rel_path, core_str_t data, designstub_error *error) {
    if (root_fd < 0 || rel_path == NULL) return fail_fs(error, ".", "bad_arg", "missing output handle or path");
    if (!designstub_rel_path_valid(core_str_from_cstr(rel_path))) {
        return fail_fs(error, rel_path, "bad_path", "output path leaves OUT or is invalid");
    }
    const char *leaf = NULL;
    int parent_fd = descend_parent(root_fd, rel_path, &leaf, error);
    if (parent_fd < 0) return 2;
    int code = write_leaf(parent_fd, leaf, data, error);
    (void)posix_fs_sys_libc.close(NULL, parent_fd);
    return code;
}

static bool ends_past_a_link(const char *out_dir) {
    size_t length = strlen(out_dir);
    if (out_dir[length - 1u] == '/') return true;
    return length > 1u && strcmp(out_dir + length - 2u, "/.") == 0;
}

int designstub_write_dir(const char *out_dir, const designstub_state *state, designstub_error *error) {
    if (out_dir == NULL || out_dir[0] == '\0' || state == NULL) {
        return fail_fs(error, ".", "bad_arg", "missing output folder or state");
    }
    if (ends_past_a_link(out_dir)) {
        return fail_fs(error, out_dir, "bad_out", "write the output folder without / or /. at its end, which would follow a link");
    }
    posix_fs_lstat_info info;
    if (posix_fs_lstat(out_dir, &info) != POSIX_FS_LSTAT_NOT_REGULAR) {
        return fail_fs(error, out_dir, "bad_out", "output folder missing, not a folder, or is a link");
    }
    int64_t root_fd = posix_fs_sys_libc.open_dir(NULL, out_dir);
    if (root_fd < 0) return fail_fs(error, out_dir, "bad_out", "output folder cannot be opened");
    int code = dir_is_empty((int)root_fd, out_dir, error) ? 0 : 2;
    for (uint32_t index = 0; code == 0 && index < state->file_count; index++) {
        code = designstub_write_path((int)root_fd, state->files[index].path, designstub_file_text(state, index), error);
    }
    (void)posix_fs_sys_libc.close(NULL, (int)root_fd);
    return code;
}
