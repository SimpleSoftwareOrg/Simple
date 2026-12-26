#include "tools/lake/straywork/straylist.h"

#include <stddef.h>
#include <string.h>

#include "lib/base/core/parse.h"

enum { STRAYLIST_GROUP_LEAST = 2 };

static bool straylist_letter(char byte) {
    char lower = core_ascii_lower(byte);
    return (lower >= 'a' && lower <= 'z') || (byte >= '0' && byte <= '9')
        || core_str_find(core_str_from_cstr("._+-"), (core_str_t){&byte, 1}) != CORE_NPOS;
}

static bool straylist_name_fits(core_str_t name) {
    for (size_t index = 0; index < name.len; index++) {
        if (!straylist_letter(name.ptr[index])) {
            return false;
        }
    }
    return name.len > 0u && name.len <= STRAYLIST_NAME_BYTES;
}

static bool straylist_group_fits(core_str_t group) {
    return group.len >= STRAYLIST_GROUP_LEAST && group.ptr[0] == '/';
}

static bool straylist_split(core_str_t text, core_str_t *parts, uint32_t most, uint32_t *count) {
    bool more = true;
    for (*count = 0; more; ++*count) {
        if (*count == most) {
            return false;
        }
        more = core_str_split_once(text, core_str_from_cstr(","), &parts[*count], &text);
    }
    return true;
}

bool straylist_read(straylist *list, core_str_t names, core_str_t groups) {
    bool fits;
    memset(list, 0, sizeof *list);
    fits = straylist_split(names, list->name, STRAYLIST_NAMES_MAX, &list->names)
        && straylist_split(groups, list->group, STRAYLIST_GROUPS_MAX, &list->groups);
    for (uint32_t index = 0; fits && index < list->names; index++) {
        fits = straylist_name_fits(list->name[index]);
    }
    for (uint32_t index = 0; fits && index < list->groups; index++) {
        fits = straylist_group_fits(list->group[index]);
    }
    return fits;
}

uint32_t straylist_find(const straylist *list, core_str_t kernel_name) {
    for (uint32_t index = 0; index < list->names; index++) {
        core_str_t name = list->name[index];
        name.len = name.len < STRAYLIST_KERNEL_BYTES ? name.len : STRAYLIST_KERNEL_BYTES;
        if (core_str_eq(name, kernel_name)) {
            return index;
        }
    }
    return STRAYLIST_NO_NAME;
}

bool straylist_booked(const straylist *list, core_str_t group) {
    for (uint32_t index = 0; index < list->groups; index++) {
        if (core_str_starts_with(group, list->group[index])) {
            return true;
        }
    }
    return false;
}
