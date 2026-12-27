#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "tools/design/step/src/designstep_internal.h"

typedef struct designstep_out_ctx {
    const posix_fs_sys_t *sys;
    designstep_state *state;
    const char *out_path;
    int dir_fd;
} designstep_out_ctx;

static bool join_input_path(char *dest, size_t cap, const char *folder, const char *name) {
    core_buf_t buf;
    if (folder == NULL || folder[0] == '\0' || !core_buf_init(&buf, dest, cap)) return false;
    core_buf_put_str(&buf, core_str_from_cstr(folder));
    if (core_buf_len(&buf) > 0u && dest[core_buf_len(&buf) - 1u] != '/') core_buf_put_char(&buf, '/');
    core_buf_put_str(&buf, core_str_from_cstr(name));
    return !core_buf_overflow(&buf);
}

static ssize_t read_once(int descriptor, void *buf, size_t cap) {
    ssize_t got = -1;
    do {
        got = read(descriptor, buf, cap);
    } while (got < 0 && errno == EINTR);
    return got;
}

static bool read_all_bytes(int descriptor, char *dest, uint32_t *length) {
    size_t used = 0u;
    while (used < DESIGNSTEP_FILE_BYTES) {
        ssize_t got = read_once(descriptor, dest + used, DESIGNSTEP_FILE_BYTES - used);
        if (got < 0) return false;
        if (got == 0) break;
        used += (size_t)got;
    }
    char extra = 0;
    if (read_once(descriptor, &extra, 1u) != 0) return false;
    *length = (uint32_t)(used & UINT32_MAX);
    return true;
}

static bool read_open_fd(designstep_state *state, designstep_where where, designstep_file_slot slot, int descriptor) {
    struct stat info;
    if (fstat(descriptor, &info) != 0 || !S_ISREG(info.st_mode)) {
        designstep_set_error(&state->error, where, "unreadable_file", "input file is missing or not a regular file");
        return false;
    }
    bool okay = read_all_bytes(descriptor, slot.dest, slot.length);
    if (!okay) designstep_set_error(&state->error, where, "unreadable_file", "input file cannot be read or exceeds 65536 bytes");
    return okay;
}

bool designstep_read_file(designstep_state *state, const char *folder, designstep_file_slot slot) {
    designstep_where where = {slot.name, 0u};
    if (!join_input_path(state->work_path, sizeof state->work_path, folder, slot.name)) {
        designstep_set_error(&state->error, where, "bad_path", "input path is invalid or too long");
        return false;
    }
    int64_t opened = posix_fs_open_file(state->work_path);
    if (opened < 0 || opened > INT_MAX) {
        designstep_set_error(&state->error, where, "unreadable_file", "input file is missing or not a regular file");
        return false;
    }
    int descriptor = opened & INT_MAX;
    bool okay = read_open_fd(state, where, slot, descriptor);
    if (close(descriptor) != 0 && okay) {
        designstep_set_error(&state->error, where, "unreadable_file", "input file cannot be read or exceeds 65536 bytes");
        okay = false;
    }
    return okay;
}

static bool is_input_name(const char *leaf) {
    return strcmp(leaf, "agreed.design") == 0 || strcmp(leaf, "result.design") == 0 || strcmp(leaf, "examples.txt") == 0;
}

static bool bad_leaf(const char *leaf) {
    size_t len = strlen(leaf);
    if (is_input_name(leaf)) return true;
    return len == 0u || len > DESIGNSTEP_NAME_BYTES || strcmp(leaf, ".") == 0 || strcmp(leaf, "..") == 0;
}

static bool copy_dir(char *dest, size_t cap, const char *path, size_t slash) {
    if (slash == 0u) return snprintf(dest, cap, "/") == 1;
    if (slash >= cap) return false;
    memcpy(dest, path, slash);
    dest[slash] = '\0';
    return true;
}

bool designstep_split_out(const char *out_path, designstep_state *state) {
    if (out_path == NULL || out_path[0] == '\0') return false;
    size_t len = strlen(out_path);
    if (len >= sizeof state->work_dir || out_path[len - 1u] == '/') return false;
    const char *slash = strrchr(out_path, '/');
    const char *leaf = slash == NULL ? out_path : slash + 1;
    if (bad_leaf(leaf)) return false;
    bool dir_ok = slash == NULL ? snprintf(state->work_dir, sizeof state->work_dir, ".") == 1
                                : copy_dir(state->work_dir, sizeof state->work_dir, out_path, (size_t)(slash - out_path));
    if (!dir_ok) return false;
    memcpy(state->work_leaf, leaf, strlen(leaf) + 1u);
    int temp_len = snprintf(state->work_temp, sizeof state->work_temp, ".%s.%ld.tmp", state->work_leaf, (long)getpid());
    return temp_len > 0 && (size_t)temp_len < sizeof state->work_temp;
}

static int64_t retry_fsync(const posix_fs_sys_t *sys, int target_fd) {
    int64_t step = -EINTR;
    while (step == -EINTR) step = sys->fsync(NULL, target_fd);
    return step;
}

static bool write_all_fd(const posix_fs_sys_t *sys, int file_fd, core_str_t data) {
    size_t done = 0u;
    while (done < data.len) {
        int64_t step = sys->write(NULL, file_fd, data.ptr + done, data.len - done);
        if (step == -EINTR) continue;
        if (step <= 0) return false;
        done += (size_t)step;
    }
    return true;
}

void designstep_drop_out_with(const char *out_path, const posix_fs_sys_t *sys, designstep_state *state) {
    if (!designstep_split_out(out_path, state)) return;
    int64_t dir_fd = sys->open_dir(NULL, state->work_dir);
    if (dir_fd < 0) return;
    (void)sys->unlinkat(NULL, (int)dir_fd, state->work_leaf);
    (void)sys->close(NULL, (int)dir_fd);
}

static int fail_write(designstep_out_ctx *ctx, const char *text) {
    (void)ctx->sys->unlinkat(NULL, ctx->dir_fd, ctx->state->work_leaf);
    (void)ctx->sys->close(NULL, ctx->dir_fd);
    designstep_set_error(&ctx->state->error, (designstep_where){ctx->out_path, 0u}, "write_failed", text);
    return 2;
}

static int commit_temp(designstep_out_ctx *ctx, int file_fd, core_str_t data) {
    bool wrote = write_all_fd(ctx->sys, file_fd, data) && retry_fsync(ctx->sys, file_fd) == 0;
    if (ctx->sys->close(NULL, file_fd) < 0) wrote = false;
    if (!wrote) {
        (void)ctx->sys->unlinkat(NULL, ctx->dir_fd, ctx->state->work_temp);
        return fail_write(ctx, "cannot write or sync report file");
    }
    if (ctx->sys->renameat(NULL, ctx->dir_fd, ctx->state->work_temp, ctx->state->work_leaf) < 0) {
        (void)ctx->sys->unlinkat(NULL, ctx->dir_fd, ctx->state->work_temp);
        return fail_write(ctx, "cannot rename report file into place");
    }
    if (retry_fsync(ctx->sys, ctx->dir_fd) < 0) return fail_write(ctx, "cannot sync output folder");
    (void)ctx->sys->close(NULL, ctx->dir_fd);
    return 0;
}

int designstep_write_out_with(const char *out_path, core_str_t data, const posix_fs_sys_t *sys, designstep_state *state) {
    if (state == NULL || sys == NULL) return 2;
    if (!designstep_split_out(out_path, state)) {
        designstep_set_error(&state->error, (designstep_where){out_path == NULL ? "" : out_path, 0u}, "bad_out",
                             "invalid output file path");
        return 2;
    }
    int64_t dir_fd = sys->open_dir(NULL, state->work_dir);
    if (dir_fd < 0) {
        designstep_set_error(&state->error, (designstep_where){out_path, 0u}, "bad_out", "cannot open output folder");
        return 2;
    }
    designstep_out_ctx ctx = {.sys = sys, .state = state, .out_path = out_path, .dir_fd = (int)dir_fd};
    int64_t file_fd = sys->openat(NULL, ctx.dir_fd, state->work_temp, POSIX_FS_OPEN_TEMP);
    if (file_fd < 0) return fail_write(&ctx, "cannot create temporary report file");
    return commit_temp(&ctx, (int)file_fd, data);
}
