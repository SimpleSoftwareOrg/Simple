#include <string.h>

#include "lib/ds/shrun/src/shrun_internal.h"

static bool byte_compare(core_str_t left, core_str_t right, int *order) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int cmp = shared == 0 ? 0 : memcmp(left.ptr, right.ptr, shared);
    if (cmp != 0) {
        *order = cmp < 0 ? -1 : 1;
        return true;
    }
    if (left.len == right.len) {
        *order = 0;
        return true;
    }
    *order = left.len < right.len ? -1 : 1;
    return true;
}

bool shrun_tree_compare(core_str_t left, core_str_t right, int *order) {
    return byte_compare(left, right, order);
}

bool shrun_tree_is_link(const treerows_row *row) {
    return row != NULL && (row->mode == TREEROWS_LINK || row->mode == TREEROWS_REPOSITORY);
}

static core_str_t overlay_path(const treerows_overlay *overlay, uint32_t index) {
    const treerows_row *row = &overlay->rows[index];
    return (core_str_t){overlay->paths + row->path_at, row->path_length};
}

static uint32_t overlay_seek(const treerows_overlay *overlay, core_str_t path) {
    uint32_t low = 0;
    uint32_t high = overlay->count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2u;
        int order = 0;
        byte_compare(overlay_path(overlay, mid), path, &order);
        if (order < 0) low = mid + 1u;
        else high = mid;
    }
    return low;
}

const treerows_row *shrun_overlay_row(const treerows_overlay *overlay, core_str_t path) {
    uint32_t spot = overlay_seek(overlay, path);
    int order = 0;
    if (spot >= overlay->count) return NULL;
    byte_compare(overlay_path(overlay, spot), path, &order);
    return order == 0 ? &overlay->rows[spot] : NULL;
}

bool shrun_tree_folder_has(const shrun *run, core_str_t path) {
    for (size_t index = 0; index < run->folder_count; index++) {
        core_str_t saved = core_str_from_cstr(run->folders[index]);
        if (!core_str_starts_with(saved, path)) continue;
        if (saved.len == path.len || saved.ptr[path.len] == '/') return true;
    }
    return false;
}

bool shrun_tree_add_folder(shrun *run, core_str_t path) {
    if (path.len == 0 || shrun_tree_folder_has(run, path)) return true;
    if (path.len >= TREEROWS_PATH_ROOM || run->folder_count >= SHRUN_FOLDERS) return shrun_other(run);
    memcpy(run->folders[run->folder_count], path.ptr, path.len);
    run->folders[run->folder_count][path.len] = 0;
    run->folder_count++;
    return true;
}

static bool open_input_has(const shrun *run, core_str_t path) {
    for (size_t index = 0; index < run->depth; index++) {
        const shrun_input *input = &run->frames[index].own;
        if (input->is_file && input->path[0] != 0 && core_str_eq(path, core_str_from_cstr(input->path))) {
            return true;
        }
    }
    return false;
}

bool shrun_tree_open_has(const shrun *run, core_str_t path) {
    for (size_t index = 0; index < run->capture_count; index++) {
        if (run->captures[index].is_file && core_str_eq(path, core_str_from_cstr(run->captures[index].path))) return true;
    }
    return open_input_has(run, path);
}

static bool is_spoken_to(const shrun *run, size_t capture) {
    const shrun_frame *frame = &run->frames[run->depth - 1u];
    for (size_t channel = 0; channel < 2u; channel++) {
        int8_t sink = frame->sinks[channel];
        if (run->spoken[channel].length != 0 && sink >= 0 && (uint8_t)sink == capture) return true;
    }
    return false;
}

bool shrun_tree_open_busy(shrun *run, core_str_t path) {
    for (size_t index = 0; index < run->capture_count; index++) {
        const shrun_capture *capture = &run->captures[index];
        treerows_entry entry = {0};
        if (!capture->is_file || !core_str_eq(path, core_str_from_cstr(capture->path))) continue;
        if (capture->length != 0 || is_spoken_to(run, index)) return true;
        if (shrun_tree_look(run, path, &entry) && entry.row != NULL && entry.row->size != 0) return true;
    }
    return false;
}

bool shrun_tree_caller_file(const shrun *run, core_str_t path) {
    treerows_entry entry = {0};
    return run->call.tree->find(run->call.tree->context, path, &entry) && entry.row != NULL;
}

static bool overlay_has_below(const treerows_overlay *overlay, core_str_t path, bool gone) {
    uint32_t spot = path.len == 0 ? 0u : overlay_seek(overlay, path);
    for (uint32_t index = spot; index < overlay->count; index++) {
        core_str_t name = overlay_path(overlay, index);
        if (path.len != 0 && !core_str_starts_with(name, path)) return false;
        if (path.len != 0 && (name.len <= path.len || name.ptr[path.len] != '/')) continue;
        if ((overlay->rows[index].mode == TREEROWS_GONE) == gone) return true;
    }
    return false;
}

static size_t pop_part(const char *buf, size_t *folder_len) {
    size_t end = *folder_len;
    size_t spot = end;
    while (spot > 0 && buf[spot - 1u] != '/') spot--;
    *folder_len = spot == 0 ? 0u : spot - 1u;
    return end - spot;
}

typedef enum shrun_walk {
    SHRUN_WALK_END = 0,
    SHRUN_WALK_SKIPPED,
    SHRUN_WALK_DESCENDED,
    SHRUN_WALK_FOUND
} shrun_walk;

static shrun_walk walk_step(const shrun *run, char buf[TREEROWS_PATH_ROOM], size_t *folder_len, size_t *skip_len) {
    treerows_entry entry = {0};
    size_t next_off = *folder_len + (*folder_len != 0 ? 1u : 0u);
    if (!shrun_tree_caller_step(run, (core_str_t){buf, *folder_len}, *skip_len, &entry)) return SHRUN_WALK_END;
    if (next_off + entry.name.len >= TREEROWS_PATH_ROOM) return SHRUN_WALK_FOUND;
    if (*folder_len != 0) buf[*folder_len] = '/';
    memcpy(buf + next_off, entry.name.ptr, entry.name.len);
    if (entry.row != NULL) {
        const treerows_row *over = shrun_overlay_row(&run->overlay, (core_str_t){buf, next_off + entry.name.len});
        if (over == NULL || over->mode != TREEROWS_GONE) return SHRUN_WALK_FOUND;
        *skip_len = entry.name.len;
        return SHRUN_WALK_SKIPPED;
    }
    *folder_len = next_off + entry.name.len;
    *skip_len = 0;
    return SHRUN_WALK_DESCENDED;
}

static bool init_walk_buf(core_str_t root, char buf[TREEROWS_PATH_ROOM], size_t *folder_len) {
    if (root.len >= TREEROWS_PATH_ROOM) return false;
    if (root.len != 0) memcpy(buf, root.ptr, root.len);
    *folder_len = root.len;
    return true;
}

static bool has_visible_in_caller(shrun *run, core_str_t root) {
    char buf[TREEROWS_PATH_ROOM];
    size_t folder_len = 0;
    size_t skip_len = 0;
    size_t seen = 0;
    if (!init_walk_buf(root, buf, &folder_len)) return false;
    while (seen < SHRUN_WALK_LIMIT) {
        shrun_walk step = walk_step(run, buf, &folder_len, &skip_len);
        shrun_spend(run, SHRUN_STEP);
        if (step == SHRUN_WALK_FOUND) return true;
        if (step == SHRUN_WALK_SKIPPED) {
            seen++;
        } else if (step == SHRUN_WALK_END) {
            if (folder_len == root.len) return false;
            skip_len = pop_part(buf, &folder_len);
        }
    }
    return true;
}

static bool look_overlay(const shrun *run, core_str_t path, treerows_entry *entry, bool *decided) {
    const treerows_row *over = shrun_overlay_row(&run->overlay, path);
    *decided = true;
    if (over != NULL && over->mode != TREEROWS_GONE) {
        *entry = (treerows_entry){path, over};
        return true;
    }
    if (overlay_has_below(&run->overlay, path, false) || shrun_tree_folder_has(run, path)) {
        *entry = (treerows_entry){path, NULL};
        return true;
    }
    *decided = over != NULL;
    return false;
}

bool shrun_tree_look(shrun *run, core_str_t path, treerows_entry *entry) {
    bool decided = false;
    bool found = false;
    if (path.len == 0) {
        *entry = (treerows_entry){path, NULL};
        return true;
    }
    found = look_overlay(run, path, entry, &decided);
    if (decided) return found;
    if (!run->call.tree->find(run->call.tree->context, path, entry)) return false;
    if (entry->row != NULL || run->overlay.count == 0) return true;
    if (!has_visible_in_caller(run, path)) return false;
    *entry = (treerows_entry){path, NULL};
    return true;
}

bool shrun_tree_emptied(shrun *run, core_str_t path) {
    treerows_entry entry = {0};
    return overlay_has_below(&run->overlay, path, true) && !shrun_tree_look(run, path, &entry);
}

bool shrun_tree_find(shrun *run, core_str_t path, treerows_entry *entry) {
    if (shrun_tree_open_busy(run, path)) return shrun_other(run);
    if (shrun_tree_look(run, path, entry)) return true;
    return shrun_tree_emptied(run, path) ? shrun_other(run) : false;
}

static bool child_on_way(core_str_t saved, core_str_t folder, core_str_t *child) {
    size_t end = folder.len == 0 ? 0u : folder.len + 1u;
    if (saved.len <= end || !core_str_starts_with(saved, folder)) return false;
    if (folder.len != 0 && saved.ptr[folder.len] != '/') return false;
    while (end < saved.len && saved.ptr[end] != '/') end++;
    *child = (core_str_t){saved.ptr, end};
    return true;
}

static bool check_empty_folders(shrun *run, core_str_t folder) {
    for (size_t index = 0; index < run->folder_count; index++) {
        core_str_t child = {0};
        if (!child_on_way(core_str_from_cstr(run->folders[index]), folder, &child)) continue;
        if (!overlay_has_below(&run->overlay, child, false) && !has_visible_in_caller(run, child)) return shrun_other(run);
    }
    return true;
}

static bool check_emptied_folders(shrun *run, core_str_t folder) {
    core_str_t last = {0};
    for (uint32_t index = 0; index < run->overlay.count; index++) {
        core_str_t name = overlay_path(&run->overlay, index);
        core_str_t child = {0};
        if (!child_on_way(name, folder, &child) || core_str_eq(child, last)) continue;
        if (shrun_tree_emptied(run, child)) return shrun_other(run);
        last = child;
    }
    return true;
}

static bool join_child_path(core_str_t folder, core_str_t name, char buf[TREEROWS_PATH_ROOM], size_t *out_len) {
    size_t len = folder.len;
    if (folder.len + (folder.len != 0 ? 1u : 0u) + name.len >= TREEROWS_PATH_ROOM) return false;
    if (folder.len != 0) {
        memcpy(buf, folder.ptr, folder.len);
        buf[len] = '/';
        len++;
    }
    memcpy(buf + len, name.ptr, name.len);
    *out_len = len + name.len;
    return true;
}

bool shrun_tree_caller_visible(shrun *run, core_str_t folder, treerows_entry entry, bool *visible) {
    char buf[TREEROWS_PATH_ROOM];
    size_t len = 0;
    const treerows_row *over = NULL;
    treerows_entry check = {0};
    if (!join_child_path(folder, entry.name, buf, &len)) return shrun_other(run);
    if (entry.row != NULL) {
        over = shrun_overlay_row(&run->overlay, (core_str_t){buf, len});
        *visible = over == NULL || over->mode != TREEROWS_GONE;
        return true;
    }
    if (!shrun_tree_look(run, (core_str_t){buf, len}, &check) || check.row != NULL) return shrun_other(run);
    *visible = true;
    return true;
}

static treerows_entry pick_listed(bool has_over, treerows_entry over_entry, bool has_call, treerows_entry call_entry) {
    int order = 0;
    if (!has_over) return call_entry;
    if (!has_call) return over_entry;
    byte_compare(over_entry.name, call_entry.name, &order);
    return order <= 0 ? over_entry : call_entry;
}

bool shrun_tree_list(shrun *run, core_str_t folder, treerows_cursor *cursor, treerows_entry *entry) {
    treerows_entry over_entry = {0};
    treerows_entry call_entry = {0};
    bool has_over = false;
    bool has_call = false;
    shrun_spend(run, SHRUN_STEP);
    if (cursor->length == 0 && (!check_empty_folders(run, folder) || !check_emptied_folders(run, folder))) return false;
    has_over = shrun_tree_next_overlay(run, folder, cursor, &over_entry);
    has_call = shrun_tree_next_caller(run, folder, cursor, &call_entry);
    if (run->answer != SHRUN_MORE || (!has_over && !has_call)) return false;
    *entry = pick_listed(has_over, over_entry, has_call, call_entry);
    if (entry->name.len >= sizeof cursor->last) return shrun_other(run);
    memcpy(cursor->last, entry->name.ptr, entry->name.len);
    cursor->length = entry->name.len;
    return true;
}

bool shrun_tree_bytes(shrun *run, const treerows_row *row, core_str_t *bytes) {
    if (row->size == 0) {
        *bytes = (core_str_t){NULL, 0};
        return true;
    }
    for (size_t index = 0; index < run->made_count; index++) {
        if (memcmp(run->made[index].digest, row->content, TREEROWS_DIGEST_BYTES) == 0) {
            *bytes = run->made[index].content;
            return true;
        }
    }
    return run->call.tree->bytes(run->call.tree->context, row, bytes);
}

static bool check_path_parts(shrun *run, core_str_t path) {
    size_t start = 0;
    for (size_t spot = 0; spot <= path.len; spot++) {
        treerows_entry entry = {0};
        if (spot < path.len && path.ptr[spot] != '/') continue;
        core_str_t part = {path.ptr + start, spot - start};
        if (part.len == 0 || core_str_eq(part, core_str_from_cstr(".")) || core_str_eq(part, core_str_from_cstr(".."))) {
            return shrun_other(run);
        }
        if (shrun_tree_look(run, (core_str_t){path.ptr, spot}, &entry) && shrun_tree_is_link(entry.row)) {
            return shrun_other(run);
        }
        start = spot + 1u;
    }
    return true;
}

static core_str_t strip_path_lead(core_str_t word, core_str_t place) {
    core_str_t rest = word;
    if (core_str_starts_with(rest, place) && rest.len > place.len && rest.ptr[place.len] == '/') {
        rest = (core_str_t){rest.ptr + place.len + 1u, rest.len - place.len - 1u};
    }
    while (core_str_starts_with(rest, core_str_from_cstr("./"))) {
        rest = (core_str_t){rest.ptr + 2u, rest.len - 2u};
    }
    if (rest.len != 0 && rest.ptr[rest.len - 1u] == '/') rest.len--;
    return rest;
}

bool shrun_tree_path(shrun *run, core_str_t word, char out[TREEROWS_PATH_ROOM], size_t *length) {
    core_str_t rest = {0};
    if (core_str_eq(word, run->call.place)) {
        *length = 0;
        return true;
    }
    rest = strip_path_lead(word, run->call.place);
    if (rest.len == 0 || core_str_eq(rest, core_str_from_cstr("."))) {
        *length = 0;
        return true;
    }
    if (rest.len > TREEROWS_PATH_MOST) return shrun_other(run);
    if (!check_path_parts(run, rest)) return false;
    memcpy(out, rest.ptr, rest.len);
    *length = rest.len;
    return true;
}

void shrun_tree_init(shrun *run) {
    run->view = (treerows_view){.base = {0}, .overlay = &run->overlay};
}
