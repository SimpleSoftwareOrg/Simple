#include <stdbool.h>
#include <stddef.h>

#include "lib/ds/folderhold/folderhold.h"
#include "lib/ds/folderhold/src/folderhold_internal.h"

enum { LOWEST_SIGN = 0x20, FOLDER_ABOVE = sizeof ".." - 1 };

static bool is_part(const unsigned char *part, size_t length) {
    if (length == 0) return false;
    return part[0] != '.' || length > FOLDER_ABOVE || (length == FOLDER_ABOVE && part[1] != '.');
}

bool folderhold_sound(core_str_t path) {
    const unsigned char *bytes = (const unsigned char *)path.ptr;
    size_t start = 0;
    if (bytes == NULL || path.len == 0 || path.len > FOLDERHOLD_PATH_BYTES) return false;
    for (size_t place = 0; place <= path.len; place++) {
        if (place < path.len && bytes[place] != '/') {
            if (bytes[place] < LOWEST_SIGN) return false;
            continue;
        }
        if (!is_part(bytes + start, place - start)) return false;
        start = place + 1;
    }
    return true;
}

static bool covers(core_str_t above, core_str_t below) {
    if (!core_str_starts_with(below, above)) return false;
    return below.len == above.len || below.ptr[above.len] == '/';
}

bool folderhold_meet(core_str_t left, core_str_t right) {
    return covers(left, right) || covers(right, left);
}

core_str_t folderhold_path_of(const folderhold_row *row) {
    return (core_str_t){row->path, row->length};
}
