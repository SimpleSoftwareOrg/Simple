#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/design/check/src/designcheck_fs.h"
#include "tools/design/check/src/designcheck_internal.h"

typedef struct designcheck_listing {
    const char *folder;
    DIR *dir;
    designcheck_next_entry next;
} designcheck_listing;

static bool is_design_name(const char *name) {
    size_t len = strlen(name);
    return len > 7u && strcmp(name + len - 7u, ".design") == 0;
}

static bool copy_name(char *dest, size_t cap, const char *src) {
    size_t len = strlen(src);
    if (len >= cap) return false;
    memcpy(dest, src, len + 1u);
    return true;
}

static bool join_path(char *dest, size_t cap, const char *folder, const char *name) {
    core_buf_t buf;
    if (!core_buf_init(&buf, dest, cap)) return false;
    core_buf_put_str(&buf, core_str_from_cstr(folder));
    if (core_buf_len(&buf) > 0u && dest[core_buf_len(&buf) - 1u] != '/') core_buf_put_char(&buf, '/');
    core_buf_put_str(&buf, core_str_from_cstr(name));
    return !core_buf_overflow(&buf);
}

static bool read_stream_bytes(FILE *handle, char *dest, uint32_t *out_len) {
    size_t got = fread(dest, 1u, DESIGNCHECK_FILE_BYTES, handle);
    if (ferror(handle) != 0) return false;
    char extra = 0;
    size_t tail = fread(&extra, 1u, 1u, handle);
    if (tail != 0u || ferror(handle) != 0) return false;
    *out_len = designcheck_u32(got);
    return true;
}

static bool read_design_file(designcheck_state *state, uint32_t slot, const char *path) {
    posix_fs_lstat_info info;
    designcheck_place where = {core_str_from_cstr(path), 0u};
    if (posix_fs_lstat(path, &info) != POSIX_FS_LSTAT_REGULAR) {
        designcheck_set_error(state, where, "unreadable_file", core_str_from_cstr("file is not a readable regular file"));
        return false;
    }
    FILE *handle = fopen(path, "rb");
    if (handle == NULL) {
        designcheck_set_error(state, where, "unreadable_file", core_str_from_cstr("cannot open file"));
        return false;
    }
    bool okay = read_stream_bytes(handle, state->scratch.raw[slot], &state->scratch.raw_lengths[slot]);
    if (fclose(handle) != 0) okay = false;
    if (!okay) designcheck_set_error(state, where, "unreadable_file", core_str_from_cstr("file could not be read or exceeds 65536 bytes"));
    return okay;
}

static void sort_inputs(designcheck_input_file *inputs, uint32_t count) {
    for (uint32_t outer = 0; outer < count; outer++) {
        for (uint32_t inner = outer + 1u; inner < count; inner++) {
            size_t left = inputs[outer].name.len;
            size_t right = inputs[inner].name.len;
            size_t limit = left < right ? left : right;
            int cmp = limit > 0u ? memcmp(inputs[outer].name.ptr, inputs[inner].name.ptr, limit) : 0;
            if (cmp > 0 || (cmp == 0 && left > right)) {
                designcheck_input_file saved = inputs[outer];
                inputs[outer] = inputs[inner];
                inputs[inner] = saved;
            }
        }
    }
}

static bool collect_entry(designcheck_state *state, const char *folder, const char *name, uint32_t *count) {
    if (!is_design_name(name)) return true;
    if (*count >= DESIGNCHECK_FILES) {
        designcheck_set_error(state, (designcheck_place){core_str_from_cstr(name), 0u}, "too_many_files",
                              core_str_from_cstr("more than 64 .design files"));
        return false;
    }
    uint32_t slot = *count;
    if (!copy_name(state->scratch.names[slot], sizeof state->scratch.names[slot], name) ||
        !join_path(state->scratch.paths[slot], sizeof state->scratch.paths[slot], folder, name)) {
        designcheck_set_error(state, (designcheck_place){core_str_from_cstr(name), 0u}, "bad_path",
                              core_str_from_cstr("path is too long"));
        return false;
    }
    if (!read_design_file(state, slot, state->scratch.paths[slot])) return false;
    state->scratch.inputs[slot].name = core_str_from_cstr(state->scratch.names[slot]);
    state->scratch.inputs[slot].text = (core_str_t){state->scratch.raw[slot], state->scratch.raw_lengths[slot]};
    (*count)++;
    return true;
}

static const struct dirent *take_entry(const designcheck_listing *listing) {
    errno = 0;
    return listing->next(listing->dir);
}

static bool scan_dir(designcheck_state *state, const designcheck_listing *listing, uint32_t *count) {
    const struct dirent *entry = take_entry(listing);
    while (entry != NULL) {
        if (!collect_entry(state, listing->folder, entry->d_name, count)) return false;
        entry = take_entry(listing);
    }
    if (errno == 0) return true;
    designcheck_set_error(state, (designcheck_place){core_str_from_cstr(listing->folder), 0u}, "unreadable_folder",
                          core_str_from_cstr("cannot read the folder to its end"));
    return false;
}

int designcheck_run_listing(const char *folder, const designcheck_options *options, designcheck_state *state, designcheck_next_entry next) {
    if (state == NULL) return 2;
    if (folder == NULL || folder[0] == '\0') {
        designcheck_set_error(state, (designcheck_place){core_str_from_cstr("."), 0u}, "bad_argument",
                              core_str_from_cstr("missing folder"));
        return 2;
    }
    DIR *dir = opendir(folder);
    if (dir == NULL) {
        designcheck_set_error(state, (designcheck_place){core_str_from_cstr(folder), 0u}, "unreadable_folder",
                              core_str_from_cstr("cannot open folder"));
        return 2;
    }
    uint32_t count = 0u;
    bool okay = scan_dir(state, &(designcheck_listing){folder, dir, next}, &count);
    (void)closedir(dir);
    if (!okay) return 2;
    sort_inputs(state->scratch.inputs, count);
    return designcheck_run(state->scratch.inputs, count, options, state);
}

int designcheck_run_folder(const char *folder, const designcheck_options *options, designcheck_state *state) {
    return designcheck_run_listing(folder, options, state, readdir);
}
