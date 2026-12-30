#include "lib/fmt/deskplan/address/deskaddress.h"

enum { DESKADDRESS_SHORTEST_PATH = sizeof "/a" - 1 };

static bool deskaddress_is_path_byte(unsigned char byte) {
    if ((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9')) {
        return true;
    }
    return byte == '.' || byte == '_' || byte == '~' || byte == '-';
}

static bool deskaddress_segment_valid(core_str_t segment, bool last) {
    if (segment.len == 0) {
        return last;
    }
    return !core_str_eq(segment, core_str_from_cstr(".")) && !core_str_eq(segment, core_str_from_cstr(".."));
}

static bool deskaddress_segments_valid(core_str_t path, size_t *bad_at) {
    size_t start = 1u;
    for (size_t idx = 1u; idx <= path.len; idx++) {
        *bad_at = idx;
        if (idx < path.len && deskaddress_is_path_byte((unsigned char)path.ptr[idx])) {
            continue;
        }
        if (idx < path.len && path.ptr[idx] != '/') {
            return false;
        }
        if (!deskaddress_segment_valid((core_str_t){path.ptr + start, idx - start}, idx == path.len)) {
            *bad_at = start;
            return false;
        }
        start = idx + 1u;
    }
    return true;
}

bool deskaddress_path(core_str_t path, size_t *bad_at) {
    *bad_at = 0;
    if (path.len < DESKADDRESS_SHORTEST_PATH || path.ptr == NULL || path.ptr[0] != '/') {
        return false;
    }
    return deskaddress_segments_valid(path, bad_at);
}

bool deskaddress_path_matches(core_str_t path, core_str_t pattern) {
    if (pattern.len > 0 && pattern.ptr[pattern.len - 1u] == '/') {
        return core_str_starts_with(path, pattern);
    }
    return core_str_eq(path, pattern);
}
