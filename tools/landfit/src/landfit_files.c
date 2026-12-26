#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/landfit/src/landfit_internal.h"

enum { LANDFIT_RM_DEPTH = 128 };

static char git_temp_path[GITRUN_PATH_BYTES + 1];
static char git_guard_dir_a[GITRUN_PATH_BYTES + 1];
static char git_guard_dir_b[GITRUN_PATH_BYTES + 1];
static char git_file_path[LANDFIT_PATH_TEXT + 1];
static char git_rm_buf[LANDFIT_RM_DEPTH + 1][GITRUN_PATH_BYTES + 1];
static char git_entry_buf[POSIX_FS_NAME_BUF];

static const char *temp_base_dir(void) {
    const char *env_tmp = getenv("TMPDIR");
    return (env_tmp != NULL && env_tmp[0] == '/') ? env_tmp : "/tmp";
}

static bool put_temp_name(const landfit_git_state *state, char out[GITRUN_PATH_BYTES + 1], const char *tail) {
    int length = snprintf(out, GITRUN_PATH_BYTES + 1u, "%s/landfit-%ld-%u%s", temp_base_dir(), (long)getpid(),
                          state->temp_seq, tail);
    return length > 0 && length <= GITRUN_PATH_BYTES;
}

static bool join_path(char *out, size_t cap, const char *base, core_str_t rel) {
    size_t base_len = strlen(base);
    if (base_len + 1u + rel.len >= cap) return false;
    memcpy(out, base, base_len);
    out[base_len] = '/';
    memcpy(out + base_len + 1u, rel.ptr, rel.len);
    out[base_len + 1u + rel.len] = '\0';
    return true;
}

static landfit_path_kind real_path_probe(const char *path) {
    posix_fs_lstat_info info;
    posix_fs_lstat_rc status = posix_fs_lstat(path, &info);
    if (status == POSIX_FS_LSTAT_MISSING) return LANDFIT_PATH_MISSING;
    if (status == POSIX_FS_LSTAT_REGULAR) return LANDFIT_PATH_REGULAR;
    if (status == POSIX_FS_LSTAT_NOT_REGULAR) return LANDFIT_PATH_DIR;
    return LANDFIT_PATH_UNSAFE;
}

static landfit_git_status prefix_status(const char *base, core_str_t rel, size_t index,
                                        landfit_path_kind (*probe)(const char *path)) {
    if (!join_path(git_file_path, sizeof git_file_path, base, (core_str_t){rel.ptr, index})) {
        return LANDFIT_GIT_ERROR;
    }
    landfit_path_kind kind = probe(git_file_path);
    if (kind == LANDFIT_PATH_MISSING) return LANDFIT_GIT_MISSING;
    if (index < rel.len) {
        return kind == LANDFIT_PATH_DIR ? LANDFIT_GIT_OK : LANDFIT_GIT_ERROR;
    }
    return kind == LANDFIT_PATH_REGULAR ? LANDFIT_GIT_OK : LANDFIT_GIT_ERROR;
}

landfit_git_status landfit_check_made_with(const char *base, core_str_t rel,
                                           landfit_path_kind (*probe)(const char *path)) {
    if (base == NULL || probe == NULL || !landfit_relative_safe(rel)) return LANDFIT_GIT_ERROR;
    for (size_t index = 1u; index <= rel.len; index++) {
        if (index < rel.len && rel.ptr[index] != '/') continue;
        landfit_git_status status = prefix_status(base, rel, index, probe);
        if (status != LANDFIT_GIT_OK) return status;
    }
    return LANDFIT_GIT_OK;
}

landfit_git_status landfit_check_made_file(const char *base, core_str_t rel) {
    return landfit_check_made_with(base, rel, real_path_probe);
}

static landfit_git_status read_regular_file(landfit_git_state *state, size_t *out_len) {
    FILE *file = fopen(git_file_path, "rb");
    if (file == NULL) return LANDFIT_GIT_ERROR;
    size_t length = fread(state->blob_buf, 1u, sizeof state->blob_buf, file);
    if (ferror(file) != 0 || fclose(file) != 0 || length >= sizeof state->blob_buf) return LANDFIT_GIT_ERROR;
    *out_len = length;
    return LANDFIT_GIT_OK;
}

static landfit_git_status hash_made_file(landfit_git_state *state, const char *base, core_str_t rel,
                                         gitrun_id *out_blob) {
    landfit_git_status safe = landfit_check_made_file(base, rel);
    if (safe != LANDFIT_GIT_OK) return safe;
    size_t length = 0u;
    if (read_regular_file(state, &length) != LANDFIT_GIT_OK) return LANDFIT_GIT_ERROR;
    landfit_git_begin(state);
    landfit_git_word(state, false, "hash-object", "");
    landfit_git_word(state, false, "-w", "");
    landfit_git_word(state, false, "--stdin", "");
    state->input = (core_str_t){state->blob_buf, length};
    if (!landfit_git_exec(state, state->work_buf, sizeof state->work_buf) || state->code != 0) return LANDFIT_GIT_ERROR;
    return landfit_parse_id_line(state->work_buf, state->output_used, out_blob) ? LANDFIT_GIT_OK : LANDFIT_GIT_ERROR;
}

static bool stage_index_entry(landfit_git_state *state, const gitrun_id *blob_id, core_str_t path, size_t *out_len) {
    size_t need = 7u + GITRUN_ID_BYTES + 1u + path.len + 1u;
    if (need >= sizeof state->commit_buf) return false;
    memcpy(state->commit_buf, "100644 ", 7u);
    memcpy(state->commit_buf + 7u, blob_id->hex, GITRUN_ID_BYTES);
    state->commit_buf[7u + GITRUN_ID_BYTES] = '\t';
    memcpy(state->commit_buf + 8u + GITRUN_ID_BYTES, path.ptr, path.len);
    state->commit_buf[8u + GITRUN_ID_BYTES + path.len] = '\0';
    *out_len = need;
    return true;
}

static bool run_update_index(landfit_git_state *state, size_t need) {
    landfit_git_begin(state);
    landfit_git_word(state, true, "GIT_INDEX_FILE=", git_temp_path);
    landfit_git_word(state, false, "update-index", "");
    landfit_git_word(state, false, "-z", "");
    landfit_git_word(state, false, "--index-info", "");
    state->input = (core_str_t){state->commit_buf, need};
    return landfit_git_exec(state, state->work_buf, sizeof state->work_buf) && state->code == 0;
}

static landfit_git_status update_one_made(landfit_git_state *state, landfit_made_batch *batch, core_str_t path) {
    gitrun_id blob_id;
    landfit_git_status status = hash_made_file(state, batch->made_dir, path, &blob_id);
    if (status != LANDFIT_GIT_OK) {
        const char *why = status == LANDFIT_GIT_MISSING ? "missing made file" : "unsafe made file";
        batch->failed_reason = core_str_from_cstr(why);
        return status;
    }
    size_t need = 0u;
    if (!stage_index_entry(state, &blob_id, path, &need)) {
        batch->failed_reason = core_str_from_cstr("made file path too long");
        return LANDFIT_GIT_ERROR;
    }
    if (run_update_index(state, need)) return LANDFIT_GIT_OK;
    batch->failed_reason = core_str_from_cstr("update-index failed");
    return LANDFIT_GIT_ERROR;
}

static bool read_temp_tree(landfit_git_state *state, const gitrun_id *tree) {
    landfit_git_begin(state);
    landfit_git_word(state, true, "GIT_INDEX_FILE=", git_temp_path);
    landfit_git_word(state, false, "read-tree", "");
    landfit_git_word(state, false, tree->hex, "");
    return landfit_git_exec(state, state->work_buf, sizeof state->work_buf) && state->code == 0;
}

static bool write_temp_tree(landfit_git_state *state, gitrun_id *out_tree) {
    landfit_git_begin(state);
    landfit_git_word(state, true, "GIT_INDEX_FILE=", git_temp_path);
    landfit_git_word(state, false, "write-tree", "");
    return landfit_git_exec(state, state->work_buf, sizeof state->work_buf) && state->code == 0 &&
           landfit_parse_id_line(state->work_buf, state->output_used, out_tree);
}

static landfit_git_status apply_made_batch(landfit_git_state *state, landfit_made_batch *batch) {
    for (uint32_t index = 0u; index < batch->count; index++) {
        landfit_git_status status = update_one_made(state, batch, batch->paths[index]);
        if (status != LANDFIT_GIT_OK) return status;
    }
    return LANDFIT_GIT_OK;
}

landfit_git_status landfit_op_replace_made(void *context, const gitrun_id *tree, landfit_made_batch *batch,
                                           gitrun_id *out_tree) {
    landfit_git_state *state = context;
    state->temp_seq += 1u;
    if (!put_temp_name(state, git_temp_path, ".index")) {
        batch->failed_reason = core_str_from_cstr("temporary folder name too long");
        return LANDFIT_GIT_ERROR;
    }
    if (!read_temp_tree(state, tree)) {
        (void)remove(git_temp_path);
        batch->failed_reason = core_str_from_cstr("read-tree failed");
        return LANDFIT_GIT_ERROR;
    }
    landfit_git_status status = apply_made_batch(state, batch);
    if (status == LANDFIT_GIT_OK && !write_temp_tree(state, out_tree)) {
        batch->failed_reason = core_str_from_cstr("write-tree failed");
        status = LANDFIT_GIT_ERROR;
    }
    (void)remove(git_temp_path);
    return status;
}

static void remove_tree(const char *path, uint32_t depth);

static void remove_one_entry(const char *path, const char *entry, uint32_t depth) {
    if (strcmp(entry, ".") == 0 || strcmp(entry, "..") == 0) return;
    char *child = git_rm_buf[depth];
    if (snprintf(child, sizeof git_rm_buf[depth], "%s/%s", path, entry) >= (int)sizeof git_rm_buf[depth]) return;
    posix_fs_lstat_info info;
    if (posix_fs_lstat(child, &info) == POSIX_FS_LSTAT_NOT_REGULAR) remove_tree(child, depth + 1u);
    else (void)unlink(child);
}

static void remove_tree(const char *path, uint32_t depth) {
    if (depth > LANDFIT_RM_DEPTH) return;
    int64_t opened = posix_fs_sys_libc.open_dir(NULL, path);
    int32_t descriptor = -1;
    if (opened < 0 || !pproc_int32_of(opened, &descriptor)) {
        (void)unlink(path);
        return;
    }
    void *iterator = NULL;
    if (posix_fs_sys_libc.dir_begin(NULL, descriptor, &iterator) >= 0) {
        while (posix_fs_sys_libc.dir_next(NULL, iterator, git_entry_buf) > 0) {
            remove_one_entry(path, git_entry_buf, depth);
        }
        posix_fs_sys_libc.dir_end(NULL, iterator);
    }
    (void)posix_fs_sys_libc.close(NULL, descriptor);
    (void)rmdir(path);
}

static uint32_t invoke_guard_program(landfit_git_state *state, const gitrun_id *before, const gitrun_id *after) {
    if (gitrun_lay(&state->handle, before, git_guard_dir_a) != GITRUN_OK) return LANDORDER_PROTECTED_NOT_KNOWN;
    if (gitrun_lay(&state->handle, after, git_guard_dir_b) != GITRUN_OK) return LANDORDER_PROTECTED_NOT_KNOWN;
    landfit_git_reset(state);
    landfit_git_word(state, false, state->guard_program, "");
    landfit_git_word(state, false, git_guard_dir_a, "");
    landfit_git_word(state, false, git_guard_dir_b, "");
    landfit_git_word(state, true, "PATH=/usr/bin:/bin", "");
    landfit_git_word(state, true, "LC_ALL=C", "");
    landfit_git_word(state, true, "HOME=/nonexistent", "");
    if (!landfit_git_exec(state, state->guard_buf, sizeof state->guard_buf) || state->code != 0) {
        return LANDORDER_PROTECTED_NOT_KNOWN;
    }
    return landfit_parse_guard((core_str_t){state->guard_buf, state->output_used});
}

uint32_t landfit_op_run_guard(void *context, const gitrun_id *before, const gitrun_id *after) {
    landfit_git_state *state = context;
    if (state->guard_program == NULL || state->guard_program[0] != '/') return LANDORDER_PROTECTED_NOT_KNOWN;
    state->temp_seq += 1u;
    if (!put_temp_name(state, git_guard_dir_a, "-a") || !put_temp_name(state, git_guard_dir_b, "-b")) {
        return LANDORDER_PROTECTED_NOT_KNOWN;
    }
    if (mkdir(git_guard_dir_a, 0700) != 0) return LANDORDER_PROTECTED_NOT_KNOWN;
    if (mkdir(git_guard_dir_b, 0700) != 0) {
        (void)rmdir(git_guard_dir_a);
        return LANDORDER_PROTECTED_NOT_KNOWN;
    }
    uint32_t answer = invoke_guard_program(state, before, after);
    remove_tree(git_guard_dir_a, 0u);
    remove_tree(git_guard_dir_b, 0u);
    return answer;
}
