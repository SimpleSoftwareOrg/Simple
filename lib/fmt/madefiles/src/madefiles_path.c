#include <stddef.h>

#include "lib/fmt/madefiles/src/madefiles_internal.h"

enum { FIRST_PRINTED = 0x20, DELETE_SIGN = 0x7F };

static bool part_ok(core_str_t part) {
    return part.len != 0 && !core_str_eq(part, (core_str_t){".", 1}) && !core_str_eq(part, (core_str_t){"..", sizeof ".." - 1u});
}

static bool is_control(char sign) {
    unsigned char byte = (unsigned char)sign;
    return byte < FIRST_PRINTED || byte == DELETE_SIGN;
}

bool madefiles_is_folder(core_str_t path) {
    return path.len != 0 && path.ptr[path.len - 1u] == '/';
}

bool madefiles_path_ok(core_str_t path) {
    size_t start = 0;
    if (path.len == 0 || path.len > MADEFILES_PATH_MOST) return false;
    for (size_t index = 0; index < path.len; index++) {
        if (is_control(path.ptr[index])) return false;
        if (path.ptr[index] != '/') continue;
        if (!part_ok((core_str_t){path.ptr + start, index - start})) return false;
        start = index + 1u;
    }
    return part_ok((core_str_t){path.ptr + start, path.len - start});
}
