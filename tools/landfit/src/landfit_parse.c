#include <string.h>

#include "tools/landfit/src/landfit_internal.h"

static bool is_control(char sign) {
    unsigned char byte = (unsigned char)sign;
    return byte < 0x20u || byte == 0x7Fu;
}

static bool can_write_name(core_str_t name, size_t most) {
    for (size_t index = 0u; index < name.len; index++) {
        if (is_control(name.ptr[index])) return false;
    }
    return name.len > 0u && name.len <= most;
}

static bool take_line(core_str_t *rest, core_str_t *line) {
    if (rest->len == 0u) {
        return false;
    }
    const char *found = memchr(rest->ptr, '\n', rest->len);
    if (found == NULL) {
        *line = *rest;
        rest->ptr += rest->len;
        rest->len = 0u;
        return true;
    }
    size_t length = (size_t)(found - rest->ptr);
    *line = (core_str_t){rest->ptr, length};
    rest->ptr += length + 1u;
    rest->len -= length + 1u;
    return true;
}

static bool parse_header_id(core_str_t value, gitrun_id *out_id) {
    return gitrun_id_from(value, out_id);
}

static bool parse_author_rest(core_str_t line, core_str_t *name, core_str_t *email) {
    core_str_t open_sep = core_str_from_cstr(" <");
    core_str_t head = {NULL, 0u};
    core_str_t tail = {NULL, 0u};
    if (!core_str_split_once(line, open_sep, &head, &tail)) {
        return false;
    }
    const char *close_ptr = memchr(tail.ptr, '>', tail.len);
    if (close_ptr == NULL) {
        return false;
    }
    size_t email_len = (size_t)(close_ptr - tail.ptr);
    if (head.len == 0u || email_len == 0u) {
        return false;
    }
    *name = head;
    *email = (core_str_t){tail.ptr, email_len};
    return true;
}

bool landfit_parse_author_line(core_str_t line, core_str_t *name, core_str_t *email) {
    if (name == NULL || email == NULL) {
        return false;
    }
    *name = (core_str_t){NULL, 0u};
    *email = (core_str_t){NULL, 0u};
    return parse_author_rest(line, name, email);
}

static bool handle_commit_line(core_str_t line, landfit_commit_info *info, bool *has_tree) {
    if (core_str_starts_with(line, core_str_from_cstr("tree "))) {
        *has_tree = parse_header_id((core_str_t){line.ptr + 5u, line.len - 5u}, &info->tree);
        return *has_tree;
    }
    if (core_str_starts_with(line, core_str_from_cstr("parent "))) {
        gitrun_id parent = {0};
        if (!parse_header_id((core_str_t){line.ptr + 7u, line.len - 7u}, &parent)) return false;
        if (info->parent_count == 0u) info->parent = parent;
        info->parent_count += 1u;
        return true;
    }
    if (core_str_starts_with(line, core_str_from_cstr("author "))) {
        return landfit_parse_author_line((core_str_t){line.ptr + 7u, line.len - 7u}, &info->author_name,
                                         &info->author_email);
    }
    return true;
}

bool landfit_parse_commit(core_str_t raw, landfit_commit_info *info) {
    if (info == NULL) return false;
    memset(info, 0, sizeof *info);
    core_str_t rest = raw;
    core_str_t line = {NULL, 0u};
    bool has_tree = false;
    while (take_line(&rest, &line)) {
        if (line.len == 0u) {
            info->message = rest;
            return has_tree && info->message.len > 0u;
        }
        if (!handle_commit_line(line, info, &has_tree)) {
            memset(info, 0, sizeof *info);
            return false;
        }
    }
    memset(info, 0, sizeof *info);
    return false;
}

static uint32_t guard_word(core_str_t word) {
    if (core_str_eq(word, core_str_from_cstr("nobody"))) {
        return LANDORDER_PROTECTED_NOBODY;
    }
    if (core_str_eq(word, core_str_from_cstr("readers"))) {
        return LANDORDER_PROTECTED_TWO_READERS;
    }
    if (core_str_eq(word, core_str_from_cstr("owner"))) {
        return LANDORDER_PROTECTED_OWNER;
    }
    if (core_str_eq(word, core_str_from_cstr("judge"))) {
        return LANDORDER_PROTECTED_JUDGE_ALONE;
    }
    return LANDORDER_PROTECTED_NOT_KNOWN;
}

uint32_t landfit_parse_guard(core_str_t output) {
    core_str_t rest = output;
    core_str_t line = {NULL, 0u};
    uint32_t found = LANDORDER_PROTECTED_NOT_KNOWN;
    uint32_t seen = 0u;
    while (take_line(&rest, &line)) {
        if (!core_str_starts_with(line, core_str_from_cstr("protected "))) {
            continue;
        }
        core_str_t word = core_str_trim((core_str_t){line.ptr + 10u, line.len - 10u});
        uint32_t parsed = guard_word(word);
        if (parsed == LANDORDER_PROTECTED_NOT_KNOWN) {
            return LANDORDER_PROTECTED_NOT_KNOWN;
        }
        found = parsed;
        seen += 1u;
    }
    return seen == 1u ? found : LANDORDER_PROTECTED_NOT_KNOWN;
}

static bool has_tests_segment(core_str_t path) {
    size_t start = 0u;
    for (size_t index = 0u; index < path.len; index++) {
        if (path.ptr[index] != '/') {
            continue;
        }
        core_str_t part = {path.ptr + start, index - start};
        if (core_str_eq(part, core_str_from_cstr("tests"))) {
            return true;
        }
        start = index + 1u;
    }
    return false;
}

bool landfit_path_is_layout(core_str_t path) {
    core_str_t suffix = core_str_from_cstr(".lock");
    if (path.len <= suffix.len) {
        return false;
    }
    core_str_t tail = {path.ptr + path.len - suffix.len, suffix.len};
    if (!core_str_eq(tail, suffix)) {
        return false;
    }
    bool under_root = core_str_starts_with(path, core_str_from_cstr("lib/")) ||
                      core_str_starts_with(path, core_str_from_cstr("systems/")) ||
                      core_str_starts_with(path, core_str_from_cstr("apps/"));
    if (!under_root) {
        return false;
    }
    return !has_tests_segment(path);
}

bool landfit_diff_has_layout(core_str_t diff_paths) {
    core_str_t cursor = diff_paths;
    core_str_t path = {NULL, 0u};
    while (gitrun_next_path(&cursor, &path)) {
        if (landfit_path_is_layout(path)) {
            return true;
        }
    }
    return false;
}

static core_str_t parent_dir(core_str_t path) {
    for (size_t index = path.len; index > 0u; index--) {
        if (path.ptr[index - 1u] == '/') {
            return (core_str_t){path.ptr, index - 1u};
        }
    }
    return core_str_from_cstr(".");
}

bool landfit_folder_has(const landfit_folder_set *set, core_str_t folder) {
    for (uint32_t index = 0u; index < set->count; index++) {
        if (core_str_eq(set->items[index], folder)) {
            return true;
        }
    }
    return false;
}

bool landfit_folder_add(landfit_folder_set *set, core_str_t folder) {
    if (folder.len == 0u) {
        folder = core_str_from_cstr(".");
    }
    if (landfit_folder_has(set, folder)) {
        return true;
    }
    size_t room = sizeof set->store - set->store_used;
    if (set->count >= LANDFIT_PACKAGES || folder.len > room) {
        set->incomplete = true;
        return false;
    }
    memcpy(set->store + set->store_used, folder.ptr, folder.len);
    set->items[set->count] = (core_str_t){set->store + set->store_used, folder.len};
    set->store_used += folder.len;
    set->count += 1u;
    return true;
}

core_str_t landfit_nearest_buck(core_str_t path, const landfit_folder_set *buck_dirs) {
    core_str_t current = parent_dir(path);
    for (;;) {
        if (landfit_folder_has(buck_dirs, current)) {
            return current;
        }
        if (core_str_eq(current, core_str_from_cstr("."))) {
            return current;
        }
        current = parent_dir(current);
    }
}

static uint32_t folder_depth(core_str_t folder) {
    if (core_str_eq(folder, core_str_from_cstr("."))) {
        return 0u;
    }
    uint32_t depth = 1u;
    for (size_t index = 0u; index < folder.len; index++) {
        if (folder.ptr[index] == '/') {
            depth += 1u;
        }
    }
    return depth;
}

static size_t folder_bytes_total(const landfit_folder_set *set) {
    size_t total = 0u;
    for (uint32_t index = 0u; index < set->count; index++) {
        total += set->items[index].len + 1u;
    }
    return total;
}

static bool has_prefix_item(const landfit_folder_set *set, uint32_t limit, core_str_t item) {
    for (uint32_t check = 0u; check < limit; check++) {
        if (core_str_eq(set->items[check], item)) return true;
    }
    return false;
}

static void keep_once(landfit_folder_set *set, uint32_t *write, core_str_t item) {
    if (has_prefix_item(set, *write, item)) return;
    set->items[*write] = item;
    *write += 1u;
}

static void raise_unwritable(landfit_folder_set *set) {
    uint32_t write = 0u;
    for (uint32_t index = 0u; index < set->count; index++) {
        core_str_t item = set->items[index];
        while (!can_write_name(item, LANDORDER_NAME_BYTES)) item = parent_dir(item);
        keep_once(set, &write, item);
    }
    set->count = write;
}

static void collapse_one_level(landfit_folder_set *set) {
    uint32_t deepest = 0u;
    for (uint32_t index = 0u; index < set->count; index++) {
        uint32_t depth = folder_depth(set->items[index]);
        if (depth > deepest) deepest = depth;
    }
    if (deepest == 0u) return;
    uint32_t write = 0u;
    for (uint32_t index = 0u; index < set->count; index++) {
        core_str_t item = folder_depth(set->items[index]) == deepest ? parent_dir(set->items[index])
                                                                     : set->items[index];
        keep_once(set, &write, item);
    }
    set->count = write;
}

static bool folder_less(core_str_t left, core_str_t right) {
    size_t common = left.len < right.len ? left.len : right.len;
    int order = common > 0u ? memcmp(left.ptr, right.ptr, common) : 0;
    return order < 0 || (order == 0 && left.len < right.len);
}

static void sort_folders(landfit_folder_set *set) {
    for (uint32_t outer = 0u; outer < set->count; outer++) {
        for (uint32_t inner = outer + 1u; inner < set->count; inner++) {
            if (folder_less(set->items[inner], set->items[outer])) {
                core_str_t saved = set->items[outer];
                set->items[outer] = set->items[inner];
                set->items[inner] = saved;
            }
        }
    }
}

static void emit_folders(const landfit_folder_set *set, landorder_step *step, char *store, size_t *used) {
    step->folders = 0u;
    for (uint32_t index = 0u; index < set->count && index < LANDORDER_FOLDERS; index++) {
        core_str_t item = set->items[index];
        if (*used + item.len > LANDFIT_FOLDER_BYTES) {
            break;
        }
        memcpy(store + *used, item.ptr, item.len);
        step->folder[step->folders].folder = (core_str_t){store + *used, item.len};
        *used += item.len;
        step->folders += 1u;
    }
}

void landfit_collapse_folders(landfit_folder_set *set, landorder_step *step, char *store, size_t *used) {
    if (set->incomplete) {
        set->items[0] = core_str_from_cstr(".");
        set->count = 1u;
    }
    raise_unwritable(set);
    while (set->count > LANDORDER_FOLDERS || folder_bytes_total(set) > LANDFIT_FOLDER_BYTES) {
        collapse_one_level(set);
    }
    sort_folders(set);
    emit_folders(set, step, store, used);
}

static bool conflict_path_fits(uint32_t kept, core_str_t path, size_t room_left) {
    return kept < LANDORDER_PATHS && can_write_name(path, LANDORDER_PATH_BYTES) && path.len <= room_left;
}

bool landfit_parse_conflicts(core_str_t raw, landfit_conflict_out *out) {
    core_str_t cursor = raw;
    core_str_t path = {NULL, 0u};
    out->found = 0u;
    out->kept = 0u;
    out->used = 0u;
    while (gitrun_next_path(&cursor, &path)) {
        out->found += 1u;
        size_t room_left = out->cap - out->used;
        if (!conflict_path_fits(out->kept, path, room_left)) {
            continue;
        }
        memcpy(out->store + out->used, path.ptr, path.len);
        out->paths[out->kept] = (core_str_t){out->store + out->used, path.len};
        out->used += path.len;
        out->kept += 1u;
    }
    return out->found > LANDORDER_PATHS || out->kept != out->found;
}

bool landfit_collect_conflicts(core_str_t raw, landfit_room *room, uint32_t *found, uint32_t *kept) {
    landfit_conflict_out out = {
        .store = room->conflict_store, .cap = sizeof room->conflict_store, .paths = room->conflict_paths,
    };
    bool cut = landfit_parse_conflicts(raw, &out);
    room->conflict_used = out.used;
    *found = out.found;
    *kept = out.kept;
    return cut;
}

static bool segment_safe(core_str_t part) {
    if (part.len == 0u) {
        return false;
    }
    if (core_str_eq(part, core_str_from_cstr(".")) || core_str_eq(part, core_str_from_cstr(".."))) {
        return false;
    }
    return true;
}

bool landfit_relative_safe(core_str_t path) {
    if (path.len == 0u || path.len > LANDORDER_PATH_BYTES || path.ptr[0] == '/') {
        return false;
    }
    size_t start = 0u;
    for (size_t index = 0u; index < path.len; index++) {
        if (is_control(path.ptr[index]) || path.ptr[index] == '\\') {
            return false;
        }
        if (path.ptr[index] == '/') {
            if (!segment_safe((core_str_t){path.ptr + start, index - start})) {
                return false;
            }
            start = index + 1u;
        }
    }
    return segment_safe((core_str_t){path.ptr + start, path.len - start});
}

bool landfit_copy_repo_path(core_str_t repository, char out[GITRUN_PATH_BYTES + 1]) {
    if (repository.len == 0u || repository.len > GITRUN_PATH_BYTES) {
        return false;
    }
    memcpy(out, repository.ptr, repository.len);
    out[repository.len] = '\0';
    return true;
}
