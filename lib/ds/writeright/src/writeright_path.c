#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/ds/writeright/src/writeright_internal.h"

enum { FIRST_PRINTABLE = 0x20, DELETE_BYTE = 0x7f };

static const core_str_t slash = {"/", 1};
static const core_str_t star = {"*", 1};
static const core_str_t dot = {".", 1};
static const core_str_t dots = {"..", 2};

static bool part_good(core_str_t part, bool star_allowed) {
    if (part.len == 0 || core_str_eq(part, dot) || core_str_eq(part, dots)) return false;
    for (size_t index = 0; index < part.len; index++) {
        unsigned char byte = (unsigned char)part.ptr[index];
        if (byte < FIRST_PRINTABLE || byte == DELETE_BYTE) return false;
        if (byte == '*' && !(star_allowed && part.len == 1)) return false;
    }
    return true;
}

bool writeright_good(core_str_t path, bool star_allowed) {
    bool more = true;
    while (more) {
        core_str_t part;
        more = core_str_split_once(path, slash, &part, &path);
        if (!part_good(part, star_allowed)) return false;
    }
    return true;
}

static bool same_part(core_str_t want, core_str_t have) {
    if (core_str_eq(have, star)) return core_str_find(want, dot) == CORE_NPOS;
    return core_str_eq(want, star) || core_str_eq(want, have);
}

size_t writeright_covers(core_str_t folder, core_str_t path) {
    size_t length = 0;
    bool folder_more = true;
    bool path_more = true;
    while (folder_more) {
        core_str_t want;
        core_str_t have;
        if (!path_more) return 0;
        folder_more = core_str_split_once(folder, slash, &want, &folder);
        path_more = core_str_split_once(path, slash, &have, &path);
        if (!same_part(want, have)) return 0;
        length += have.len + (length == 0 ? 0u : 1u);
    }
    return length;
}
