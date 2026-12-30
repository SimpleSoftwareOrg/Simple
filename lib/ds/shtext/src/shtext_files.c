#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { THIS_FOLDER = sizeof "./" - 1 };

core_str_t shtext_norm_path(core_str_t place, core_str_t path) {
    if (place.len != 0 && path.len > place.len && core_str_starts_with(path, place) && path.ptr[place.len] == '/') {
        path = shtext_behind(path, place.len + 1u);
    }
    while (path.len >= THIS_FOLDER && path.ptr[0] == '.' && path.ptr[1] == '/') {
        path = shtext_behind(path, THIS_FOLDER);
    }
    return path;
}

static bool has_duplicate(const shtext_run *run, core_str_t norm) {
    const shtext_file *files = run->call.memory->files;
    for (size_t index = 0; index < run->opened; index++) {
        core_str_t before = shtext_norm_path(run->call.place, files[index].path);
        if (core_str_eq(before, norm)) return true;
    }
    return false;
}

static bool is_sed_inplace(const shtext_run *run) {
    return strcmp(run->word->name, "sed") == 0 && shtext_has(run, SHTEXT_SED_INPLACE);
}

static bool open_tree_file(shtext_run *run, shtext_file *file) {
    const treerows_port *tree = run->call.tree;
    core_str_t norm = shtext_norm_path(run->call.place, file->path);
    treerows_entry entry = {0};
    if (tree == NULL || !treerows_path_ok(norm)) return false;
    if (is_sed_inplace(run) && has_duplicate(run, norm)) return false;
    if (!tree->find(tree->context, norm, &entry) || entry.row == NULL) return false;
    if (entry.row->mode != TREEROWS_PLAIN && entry.row->mode != TREEROWS_EXECUTABLE) return false;
    return tree->bytes(tree->context, entry.row, &file->bytes);
}

static bool open_input(shtext_run *run, shtext_file *file) {
    if (run->input_read || is_sed_inplace(run)) return false;
    run->input_read = true;
    file->bytes = run->call.input;
    return true;
}

void shtext_open_file(shtext_run *run) {
    shtext_file *file = &run->call.memory->files[run->opened];
    bool ok = shtext_is(file->path, "-") ? open_input(run, file) : open_tree_file(run, file);
    if (!ok || file->bytes.len > SHTEXT_INPUT - run->rest) {
        run->not_ours = true;
        return;
    }
    run->rest += file->bytes.len;
    run->opened++;
    if (run->opened == run->file_count) {
        run->file = 0;
        run->source = run->call.memory->files[0].bytes;
    }
}

bool shtext_line(shtext_run *run, core_str_t *line) {
    while (run->source.len == 0) {
        if (run->single || run->file + 1u >= run->file_count) return false;
        run->file++;
        run->source = run->call.memory->files[run->file].bytes;
    }
    const char *end = memchr(run->source.ptr, '\n', run->source.len);
    size_t length = end == NULL ? run->source.len : (size_t)(end - run->source.ptr);
    *line = (core_str_t){run->source.ptr, length};
    run->ended = end != NULL;
    run->source = shtext_behind(run->source, length + (run->ended ? 1u : 0u));
    run->rest -= length + (run->ended ? 1u : 0u);
    shtext_spend(run, length);
    return true;
}

bool shtext_valid_utf8(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        size_t length = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}
