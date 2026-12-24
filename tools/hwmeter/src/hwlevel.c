#include "tools/hwmeter/hwlevel.h"

#include <stdbool.h>
#include <string.h>

static bool hwlevel_part_valid(core_str_t part) {
    return part.len > 0u && !core_str_eq(part, core_str_from_cstr(".")) && !core_str_eq(part, core_str_from_cstr(".."))
        && memchr(part.ptr, '\n', part.len) == NULL && memchr(part.ptr, '\0', part.len) == NULL;
}

static bool hwlevel_path_valid(core_str_t path) {
    core_str_t rest = path;
    core_str_t part;
    bool more = path.len > 1u;
    if (path.len >= HWLEVEL_PATH_MAX || !core_str_starts_with(path, core_str_from_cstr("/"))) {
        return false;
    }
    (void)core_str_split_once(rest, core_str_from_cstr("/"), &part, &rest);
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("/"), &part, &rest);
        if (!hwlevel_part_valid(part)) {
            return false;
        }
    }
    return true;
}

static bool hwlevel_ends(core_str_t path, size_t length) {
    return length == path.len || path.ptr[length] == '/';
}

static size_t hwlevel_common(core_str_t left, core_str_t right) {
    size_t kept = 1;
    for (size_t length = 1; length <= left.len && length <= right.len && left.ptr[length - 1u] == right.ptr[length - 1u]; length++) {
        kept = hwlevel_ends(left, length) && hwlevel_ends(right, length) ? length : kept;
    }
    return kept;
}

static hwlevel_rc hwlevel_add_given(hwlevel_set *set, core_str_t path) {
    if (!hwlevel_path_valid(path)) {
        return HWLEVEL_BAD_PATH;
    }
    if (set->givens == HWLEVEL_GIVEN_MAX) {
        return HWLEVEL_TOO_MANY;
    }
    for (uint32_t index = 0; index < set->givens; index++) {
        size_t common = hwlevel_common(set->given[index], path);
        if (common == path.len || common == set->given[index].len) {
            return HWLEVEL_INSIDE;
        }
    }
    set->given[set->givens++] = path;
    return HWLEVEL_OK;
}

static hwlevel_rc hwlevel_add_groups(hwlevel_set *set, core_str_t lowest) {
    for (size_t length = 1; length <= lowest.len; length++) {
        if (length > 1u && !hwlevel_ends(lowest, length)) {
            continue;
        }
        if (set->groups == HWLEVEL_GROUPS_MAX) {
            return HWLEVEL_TOO_DEEP;
        }
        set->group[set->groups++] = (core_str_t){lowest.ptr, length};
    }
    return HWLEVEL_OK;
}

hwlevel_rc hwlevel_find(core_str_t own, core_str_t given, hwlevel_set *set) {
    core_str_t lowest = {set->own, own.len};
    hwlevel_rc result = HWLEVEL_OK;
    bool more = true;
    if (!hwlevel_path_valid(own)) {
        return HWLEVEL_NO_OWN;
    }
    memset(set, 0, sizeof *set);
    memcpy(set->own, own.ptr, own.len);
    while (more && result == HWLEVEL_OK) {
        core_str_t path;
        more = core_str_split_once(given, core_str_from_cstr(","), &path, &given);
        result = hwlevel_add_given(set, path);
        lowest.len = result == HWLEVEL_OK ? hwlevel_common(lowest, path) : lowest.len;
    }
    return result == HWLEVEL_OK ? hwlevel_add_groups(set, lowest) : result;
}
