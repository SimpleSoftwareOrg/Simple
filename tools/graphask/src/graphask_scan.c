#include <dirent.h>
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/graphask/src/graphask_internal.h"

graphask_limits graphask_default_limits(void) {
    graphask_limits limits;
    limits.max_files = GRAPHASK_MAX_FILES;
    limits.max_dirs = GRAPHASK_MAX_DIRS;
    limits.max_depth = GRAPHASK_MAX_DEPTH;
    limits.max_path_bytes = GRAPHASK_MAX_PATH;
    limits.max_file_bytes = GRAPHASK_MAX_FILE_BYTES;
    return limits;
}

static bool join_rel(char *out, size_t room, core_str_t folder, const char *name) {
    core_buf_t buffer;
    if (!core_buf_init(&buffer, out, room)) return false;
    if (folder.len > 0u) {
        core_buf_put_str(&buffer, folder);
        core_buf_put_char(&buffer, '/');
    }
    core_buf_put_str(&buffer, core_str_from_cstr(name));
    return !core_buf_overflow(&buffer);
}

static bool build_full(graphask_state *state, core_str_t rel_path) {
    core_buf_t buffer;
    if (!core_buf_init(&buffer, state->full_path, sizeof state->full_path)) return false;
    core_buf_put(&buffer, state->root_path, state->root_len);
    if (rel_path.len > 0u) {
        if (state->root_len > 0u && state->root_path[state->root_len - 1u] != '/') {
            core_buf_put_char(&buffer, '/');
        }
        core_buf_put_str(&buffer, rel_path);
    }
    return !core_buf_overflow(&buffer);
}

static bool is_dot(const char *name) {
    return (name[0] == '.' && name[1] == '\0') || (name[0] == '.' && name[1] == '.' && name[2] == '\0');
}

static bool is_ignored_root(const char *name) {
    return strcmp(name, ".git") == 0 || strcmp(name, "gate") == 0 ||
           strcmp(name, "buck-out") == 0 || strcmp(name, "cache") == 0;
}

static bool read_bytes(graphask_state *state, FILE *handle, size_t *out_len) {
    size_t limit = state->limits.max_file_bytes;
    size_t got = fread(state->file_buf, 1u, limit, handle);
    char extra = 0;
    if (ferror(handle) != 0) return false;
    if (fread(&extra, 1u, 1u, handle) != 0u || ferror(handle) != 0) return false;
    *out_len = got;
    return true;
}

static int check_regular(graphask_state *state, core_str_t rel_path) {
    posix_fs_lstat_info info;
    if (!build_full(state, rel_path)) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "full path too long", rel_path);
    }
    if (posix_fs_lstat(state->full_path, &info) != POSIX_FS_LSTAT_REGULAR) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "file is not a regular file", rel_path);
    }
    return GRAPHASK_OK;
}

static int read_file_full(graphask_state *state, core_str_t rel_path, size_t *out_len) {
    FILE *handle;
    bool okay;
    int status = check_regular(state, rel_path);
    if (status != GRAPHASK_OK) return status;
    handle = fopen(state->full_path, "rb");
    if (handle == NULL) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "cannot open file", rel_path);
    }
    okay = read_bytes(state, handle, out_len);
    if (fclose(handle) != 0) okay = false;
    return okay ? GRAPHASK_OK : graphask_fail(state, GRAPHASK_EXIT_IO, "cannot read file or file too large", rel_path);
}

static bool read_callback(void *context, core_str_t path, core_str_t *text) {
    graphask_state *state = context;
    size_t length = 0u;
    if (read_file_full(state, path, &length) != GRAPHASK_OK) return false;
    state->file_read_count++;
    *text = (core_str_t){state->file_buf, length};
    return true;
}

static int enqueue_dir(graphask_state *state, core_str_t rel_path, uint32_t depth) {
    uint32_t slot = state->dir_tail;
    if (depth > state->limits.max_depth) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "directory depth exceeded", rel_path);
    }
    if (state->dir_tail >= state->limits.max_dirs || state->dir_tail >= GRAPHASK_MAX_DIRS) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "too many directories", rel_path);
    }
    memcpy(state->dirs[slot], rel_path.ptr, rel_path.len);
    state->dirs[slot][rel_path.len] = '\0';
    state->dir_depths[slot] = depth;
    state->dir_tail++;
    return GRAPHASK_OK;
}

static int record_file(graphask_state *state, core_str_t rel_path) {
    uint32_t slot = state->entry_count;
    size_t length = 0u;
    int code;
    if (slot >= state->limits.max_files || slot >= GRAPHASK_MAX_FILES) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "too many files", rel_path);
    }
    memcpy(state->paths[slot], rel_path.ptr, rel_path.len);
    state->paths[slot][rel_path.len] = '\0';
    code = read_file_full(state, rel_path, &length);
    if (code != GRAPHASK_OK) return code;
    state->entries[slot].path = (core_str_t){state->paths[slot], rel_path.len};
    if (!sha256_of(state->file_buf, length, state->entries[slot].content.bytes)) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "cannot hash file", rel_path);
    }
    state->entry_count++;
    return GRAPHASK_OK;
}

static int classify_entry(graphask_state *state, core_str_t rel_path, uint32_t depth) {
    posix_fs_lstat_info info;
    posix_fs_lstat_rc kind = posix_fs_lstat(state->full_path, &info);
    struct stat stat_info;
    if (kind == POSIX_FS_LSTAT_REGULAR) return record_file(state, rel_path);
    if (kind == POSIX_FS_LSTAT_NOT_REGULAR && stat(state->full_path, &stat_info) == 0 && S_ISDIR(stat_info.st_mode)) {
        return enqueue_dir(state, rel_path, depth + 1u);
    }
    if (kind == POSIX_FS_LSTAT_SYMLINK || kind == POSIX_FS_LSTAT_NOT_REGULAR) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "non-regular entry refused", rel_path);
    }
    return graphask_fail(state, GRAPHASK_EXIT_IO, "cannot inspect entry", rel_path);
}

static int handle_entry(graphask_state *state, core_str_t folder, uint32_t depth, const char *name) {
    core_str_t rel_path;
    if (is_dot(name)) return GRAPHASK_OK;
    if (folder.len == 0u && is_ignored_root(name)) return GRAPHASK_OK;
    if (!join_rel(state->line_buf, state->limits.max_path_bytes + 1u, folder, name)) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "relative path too long", core_str_from_cstr(name));
    }
    rel_path = core_str_from_cstr(state->line_buf);
    if (!build_full(state, rel_path)) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "full path too long", rel_path);
    }
    return classify_entry(state, rel_path, depth);
}

static bool is_bad_scan_end(DIR *handle, int status, bool read_failed) {
    bool close_failed = closedir(handle) != 0;
    return status == GRAPHASK_OK && (read_failed || close_failed);
}

static int scan_entries(graphask_state *state, DIR *handle, core_str_t folder, uint32_t depth) {
    int status = GRAPHASK_OK;
    struct dirent *entry;
    errno = 0;
    entry = readdir(handle);
    while (entry != NULL && status == GRAPHASK_OK) {
        status = handle_entry(state, folder, depth, entry->d_name);
        errno = 0;
        entry = status == GRAPHASK_OK ? readdir(handle) : NULL;
    }
    return status;
}

static int scan_one_dir(graphask_state *state, uint32_t dir_index) {
    core_str_t folder = core_str_from_cstr(state->dirs[dir_index]);
    DIR *handle;
    int status;
    if (!build_full(state, folder)) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "full path too long", folder);
    }
    handle = opendir(state->full_path);
    if (handle == NULL) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "cannot open directory", core_str_from_cstr(state->full_path));
    }
    status = scan_entries(state, handle, folder, state->dir_depths[dir_index]);
    if (is_bad_scan_end(handle, status, errno != 0)) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "cannot read directory", core_str_from_cstr(state->full_path));
    }
    return status;
}

static int map_build_error(graphask_state *state, buildgraph_answer answer) {
    static const char *const reasons[] = {"made", "file list not sorted", "file disappeared",
                                          "bad BUCK file", "buildgraph table full", "hash failed"};
    uint32_t index = answer.code <= BUILDGRAPH_NO_HASH ? answer.code : BUILDGRAPH_NO_HASH;
    return graphask_fail(state, GRAPHASK_EXIT_GRAPH, reasons[index], answer.path);
}

int graphask_build_entries(graphask_state *state, const buildgraph_source *source) {
    buildgraph_answer answer;
    if (state == NULL || source == NULL) return GRAPHASK_EXIT_USAGE;
    answer = buildgraph_make(&state->graph, NULL, source, &state->work);
    if (answer.code != BUILDGRAPH_MADE) return map_build_error(state, answer);
    return GRAPHASK_OK;
}

static bool clamp_limits(graphask_state *state, const graphask_limits *limits) {
    graphask_limits chosen = limits != NULL ? *limits : graphask_default_limits();
    if (chosen.max_path_bytes > GRAPHASK_MAX_PATH || chosen.max_file_bytes > GRAPHASK_MAX_FILE_BYTES) return false;
    if (chosen.max_files > GRAPHASK_MAX_FILES || chosen.max_dirs > GRAPHASK_MAX_DIRS) return false;
    if (chosen.max_depth > GRAPHASK_MAX_DEPTH) return false;
    state->limits = chosen;
    return true;
}

static int set_root(graphask_state *state, const char *root) {
    size_t len = root != NULL ? strlen(root) : 0u;
    struct stat info;
    if (len == 0u || len > GRAPHASK_MAX_FULL_PATH) {
        return graphask_fail(state, GRAPHASK_EXIT_USAGE, "invalid root directory", (core_str_t){0});
    }
    memcpy(state->root_path, root, len);
    state->root_path[len] = '\0';
    state->root_len = len;
    if (stat(state->root_path, &info) != 0 || !S_ISDIR(info.st_mode)) {
        return graphask_fail(state, GRAPHASK_EXIT_IO, "cannot open directory", core_str_from_cstr(root));
    }
    return GRAPHASK_OK;
}

static void reset_scan(graphask_state *state) {
    state->error_buf[0] = '\0';
    state->entry_count = 0u;
    state->dir_head = 0u;
    state->dir_tail = 0u;
    state->file_read_count = 0u;
}

static int walk_all_dirs(graphask_state *state) {
    int status = enqueue_dir(state, (core_str_t){"", 0u}, 0u);
    while (status == GRAPHASK_OK && state->dir_head < state->dir_tail) {
        status = scan_one_dir(state, state->dir_head);
        state->dir_head++;
    }
    return status;
}

int graphask_load_dir(graphask_state *state, const char *root, const graphask_limits *limits) {
    buildgraph_source source;
    int status;
    if (state == NULL) return GRAPHASK_EXIT_USAGE;
    reset_scan(state);
    if (!clamp_limits(state, limits)) {
        return graphask_fail(state, GRAPHASK_EXIT_USAGE, "limits exceed maximum", (core_str_t){0});
    }
    status = set_root(state, root);
    if (status == GRAPHASK_OK) status = walk_all_dirs(state);
    if (status != GRAPHASK_OK) return status;
    graphask_sort_entries(state->entries, state->entry_count);
    source = (buildgraph_source){state->entries, state->entry_count, {{0}}, state, read_callback};
    return graphask_build_entries(state, &source);
}
