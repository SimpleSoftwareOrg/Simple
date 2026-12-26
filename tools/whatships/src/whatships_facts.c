#include "tools/whatships/whatships.h"

static bool covers(core_str_t path, core_str_t folder) {
    if (path.len > 0 && path.ptr[path.len - 1u] == '/') return core_str_starts_with(folder, path);
    return core_str_eq(folder, path);
}

relclass_folder whatships_marks_of(const whatships_mark *table, uint32_t count, core_str_t folder) {
    relclass_folder found = {.marks = 0, .known = false};
    size_t longest = 0;
    for (uint32_t index = 0; index < count; index++) {
        const core_str_t path = core_str_from_cstr(table[index].path);
        if (path.len <= longest || !covers(path, folder)) continue;
        longest = path.len;
        found = (relclass_folder){.marks = table[index].marks, .known = true};
    }
    return found;
}

bool whatships_is_module(core_str_t folder) {
    core_str_t rest = folder;
    core_str_t last = folder;
    uint32_t parts = 1;
    while (core_str_split_once(rest, core_str_from_cstr("/"), &last, &rest)) parts++;
    if (core_str_eq(last, core_str_from_cstr("catalog"))) return false;
    if (core_str_starts_with(folder, core_str_from_cstr("lib/mod/"))) return true;
    return parts >= 4 && core_str_starts_with(folder, core_str_from_cstr("systems/"));
}

void whatships_facts(const whatships_change *change, relclass_facts *facts) {
    const bool is_whole = change->folder_count == change->folders_changed;
    *facts = (relclass_facts){
        .folders = {.rows = change->marks, .count = change->folder_count, .changed = change->folders_changed, .known = true},
        .handlers = {.rows = NULL, .count = 0, .changed = change->modules, .known = is_whole && change->modules == 0},
        .kinds = {.known = false},
        .result = RELCLASS_RESULT_NONE,
        .state = RELCLASS_STATE_NOT_KNOWN,
    };
    if (change->before != NULL) facts->before = change->before->digest;
    if (change->after != NULL) facts->after = change->after->digest;
}

uint64_t whatships_limit_of(const whatships_limits *limits, core_str_t app) {
    for (uint32_t index = 0; index < limits->count; index++) {
        if (core_str_eq(core_str_from_cstr(limits->rows[index].app), app)) return limits->rows[index].bytes;
    }
    return 0;
}

uint64_t whatships_too_much(const whatships_change *change, uint64_t limit_bytes) {
    if (change->after == NULL || limit_bytes == 0 || change->after->room_bytes <= limit_bytes) return 0;
    return change->after->room_bytes - limit_bytes;
}
