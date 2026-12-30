#include <errno.h>
#include <string.h>

#include "lib/drv/treeput/src/treeput_parts.h"

core_str_t treeput_folder_of(core_str_t path) {
    size_t length = path.len;
    while (length != 0 && path.ptr[length - 1u] != '/') length--;
    return (core_str_t){path.ptr, length == 0 ? 0 : length - 1u};
}

static void treeput_drop_above(treeput *folder) {
    const treeput_config *config = &folder->config;
    if (folder->above >= 0 && folder->above != folder->tree) config->sys->close(config->sys_context, folder->above);
    folder->above = folder->tree;
    folder->above_length = 0;
}

treeput_rc treeput_enter(treeput *folder) {
    const treeput_config *config = &folder->config;
    const treeput_place tree = treeput_outer(folder, "tree");
    folder->tree = config->sys->open(config->sys_context, &tree);
    folder->above = folder->tree;
    folder->above_length = 0;
    return treeput_code(folder->tree);
}

void treeput_leave(treeput *folder) {
    const treeput_config *config = &folder->config;
    treeput_drop_above(folder);
    if (folder->tree >= 0) config->sys->close(config->sys_context, folder->tree);
    folder->tree = -1;
    folder->above = -1;
}

static bool treeput_was_folder(const treeput *folder, core_str_t path) {
    treerows_entry entry;
    return treerows_find(&folder->walk.held, path, &entry) && entry.row == NULL;
}

static int treeput_open_one(treeput *folder, const char *name, core_str_t path, bool make) {
    const treeput_config *config = &folder->config;
    const treeput_place place = {folder->above, name};
    const int opened = config->sys->open(config->sys_context, &place);
    int made;
    if (opened != -ENOENT || !make || treeput_was_folder(folder, path)) return opened;
    made = config->sys->make(config->sys_context, &place);
    return made < 0 ? made : config->sys->open(config->sys_context, &place);
}

static treeput_rc treeput_go_down(treeput *folder, core_str_t path, bool make) {
    size_t begin = 0;
    treeput_drop_above(folder);
    for (size_t place = 0; place <= path.len; place++) {
        int opened;
        if (folder->path[place] != '\0') continue;
        opened = treeput_open_one(folder, folder->path + begin, (core_str_t){path.ptr, place}, make);
        if (opened < 0) return treeput_code(opened);
        treeput_drop_above(folder);
        folder->above = opened;
        begin = place + 1u;
    }
    memcpy(folder->above_path, folder->path, path.len);
    folder->above_length = path.len;
    return TREEPUT_OK;
}

static bool treeput_is_above(const treeput *folder, size_t length) {
    return length == folder->above_length && memcmp(folder->path, folder->above_path, length) == 0;
}

static void treeput_keep_path(treeput *folder, core_str_t path) {
    memcpy(folder->path, path.ptr, path.len);
    for (size_t index = 0; index < path.len; index++) {
        if (folder->path[index] == '/') folder->path[index] = '\0';
    }
    folder->path[path.len] = '\0';
}

treeput_rc treeput_find_place(treeput *folder, core_str_t path, bool make, treeput_place *place) {
    treeput_rc result = TREEPUT_OK;
    size_t length;
    if (!treerows_path_ok(path)) return TREEPUT_ARGUMENT;
    length = treeput_folder_of(path).len;
    treeput_keep_path(folder, path);
    if (length == 0) treeput_drop_above(folder);
    if (length != 0 && !treeput_is_above(folder, length)) result = treeput_go_down(folder, (core_str_t){path.ptr, length}, make);
    *place = (treeput_place){folder->above, folder->path + (length == 0 ? 0 : length + 1u)};
    return result;
}
