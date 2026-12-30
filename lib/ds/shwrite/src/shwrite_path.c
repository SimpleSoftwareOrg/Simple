#include <string.h>

#include "lib/ds/shwrite/src/shwrite_internal.h"

bool shwrite_ends_slash(core_str_t word) {
    return word.len != 0 && word.ptr[word.len - 1u] == '/';
}

core_str_t shwrite_base(core_str_t path) {
    size_t pos = path.len;
    while (pos > 0 && path.ptr[pos - 1u] != '/') pos--;
    return shwrite_behind(path, pos);
}

static core_str_t strip_place(core_str_t word, core_str_t place) {
    if (place.len == 0) return word;
    if (core_str_eq(word, place)) return (core_str_t){word.ptr, 0};
    if (core_str_starts_with(word, place) && word.len > place.len && word.ptr[place.len] == '/') {
        return shwrite_behind(word, place.len + 1u);
    }
    return word;
}

enum { THIS_FOLDER = sizeof "./" - 1 };

static core_str_t trim_dots(core_str_t word) {
    while (word.len >= THIS_FOLDER && word.ptr[0] == '.' && word.ptr[1] == '/') {
        word = shwrite_behind(word, THIS_FOLDER);
    }
    if (word.len != 0 && word.ptr[word.len - 1u] == '/') word.len--;
    if (shwrite_is(word, ".")) word.len = 0;
    return word;
}

static bool parents_clean(shwrite_work *work, core_str_t path) {
    treerows_entry entry = {0};
    for (size_t pos = 0; pos < path.len; pos++) {
        if (path.ptr[pos] != '/') continue;
        core_str_t parent = {path.ptr, pos};
        int found = shwrite_look(work, parent, &entry);
        if (found == SHWRITE_LOOK_LINK || found == SHWRITE_LOOK_REPO) {
            return shwrite_other_path(work, path, " leads through a link or another repository");
        }
    }
    return true;
}

bool shwrite_names_file(const shwrite_work *work, core_str_t word) {
    return !shwrite_ends_slash(word) && treerows_path_ok(trim_dots(strip_place(word, work->call->place)));
}

bool shwrite_path(shwrite_work *work, core_str_t word, core_str_t *out) {
    if (word.len == 0) return shwrite_other_quoted(work, word, " is no path");
    core_str_t clean = trim_dots(strip_place(word, work->call->place));
    if (clean.len == 0) {
        *out = clean;
        return true;
    }
    if (!treerows_path_ok(clean)) return shwrite_other_quoted(work, word, " is no path");
    if (!parents_clean(work, clean)) return false;
    *out = clean;
    return true;
}

uint8_t shwrite_look(const shwrite_work *work, core_str_t path, treerows_entry *entry) {
    const treerows_port *tree = work->call->tree;
    entry->row = NULL;
    if (path.len == 0) return SHWRITE_LOOK_FOLDER;
    if (!tree->find(tree->context, path, entry)) {
        entry->row = NULL;
        return SHWRITE_LOOK_NONE;
    }
    if (entry->row == NULL) return SHWRITE_LOOK_FOLDER;
    if (entry->row->mode == TREEROWS_LINK) return SHWRITE_LOOK_LINK;
    if (entry->row->mode == TREEROWS_REPOSITORY) return SHWRITE_LOOK_REPO;
    return SHWRITE_LOOK_FILE;
}

bool shwrite_read_bytes(shwrite_work *work, core_str_t path, const treerows_row *row, core_str_t *out) {
    const treerows_port *tree = work->call->tree;
    if (tree->bytes(tree->context, row, out)) return true;
    return shwrite_other_path(work, path, ": the content of this file is not here; give the whole file with write");
}

bool shwrite_join(core_str_t folder, core_str_t name, char out[TREEROWS_PATH_ROOM], core_str_t *slice) {
    size_t slash = folder.len == 0 ? 0 : 1;
    if (name.len > TREEROWS_PATH_MOST - slash) return false;
    if (folder.len > TREEROWS_PATH_MOST - slash - name.len) return false;
    if (folder.len != 0) memcpy(out, folder.ptr, folder.len);
    if (slash != 0) out[folder.len] = '/';
    if (name.len != 0) memcpy(out + folder.len + slash, name.ptr, name.len);
    *slice = (core_str_t){out, folder.len + slash + name.len};
    return true;
}
