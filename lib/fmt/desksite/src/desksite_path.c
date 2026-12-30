#include "lib/base/core/hex.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/deskplan/address/deskaddress.h"
#include "lib/fmt/desksite/src/desksite_internal.h"

enum { DESKSITE_NIBBLE_BITS = 4 };

typedef struct desksite_normal_t {
    char text[DESKSITE_PATH_CAP];
    size_t len;
} desksite_normal_t;

static const char desksite_free_bytes[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._~-";

static bool desksite_free_byte(uint32_t byte, char *out) {
    for (size_t idx = 0; desksite_free_bytes[idx] != '\0'; idx++) {
        if ((unsigned char)desksite_free_bytes[idx] == byte) {
            *out = desksite_free_bytes[idx];
            return true;
        }
    }
    return false;
}

static bool desksite_hidden_byte(core_str_t digits, char *out) {
    if (digits.len < CORE_HEX_SIGNS_OF_BYTE) {
        return false;
    }
    int high = core_parse_hex_nibble(digits.ptr[0]);
    int low = core_parse_hex_nibble(digits.ptr[1]);
    if (high < 0 || low < 0) {
        return false;
    }
    return desksite_free_byte((uint32_t)high << DESKSITE_NIBBLE_BITS | (uint32_t)low, out);
}

static bool desksite_unescape(core_str_t path, size_t *pos, char *out) {
    if (path.ptr[*pos] != '%') {
        *out = path.ptr[*pos];
        return true;
    }
    if (!desksite_hidden_byte((core_str_t){path.ptr + *pos + 1u, path.len - *pos - 1u}, out)) {
        return false;
    }
    *pos += CORE_HEX_SIGNS_OF_BYTE;
    return true;
}

static bool desksite_normalise(core_str_t path, desksite_normal_t *out) {
    size_t bad_at = 0;
    out->len = 0;
    if (path.ptr == NULL || path.len > (size_t)DESKSITE_PATH_MAX) {
        return false;
    }
    for (size_t pos = 0; pos < path.len; pos++) {
        if (!desksite_unescape(path, &pos, &out->text[out->len])) {
            return false;
        }
        out->len++;
    }
    return deskaddress_path((core_str_t){out->text, out->len}, &bad_at);
}

bool desksite_path_is_normal(core_str_t path) {
    size_t bad_at = 0;
    return deskaddress_path(path, &bad_at);
}

static bool desksite_starts_with(core_str_t text, core_str_t head) {
    if (text.len < head.len) {
        return false;
    }
    for (size_t idx = 0; idx < head.len; idx++) {
        if (core_ascii_lower(text.ptr[idx]) != core_ascii_lower(head.ptr[idx])) {
            return false;
        }
    }
    return true;
}

static core_str_t desksite_without_end(core_str_t path) {
    size_t len = path.len > 0 && path.ptr[path.len - 1u] == '/' ? path.len - 1u : path.len;
    return (core_str_t){path.ptr, len};
}

bool desksite_path_meets_never(core_str_t path, core_str_t never) {
    core_str_t bare_path = desksite_without_end(path);
    core_str_t bare_never = desksite_without_end(never);
    if (bare_path.len == bare_never.len && desksite_starts_with(bare_path, bare_never)) {
        return true;
    }
    return bare_never.len != never.len && desksite_starts_with(path, never);
}

bool desksite_path_holds_never(const desksite_t *site, core_str_t path) {
    if (path.len == 0 || path.ptr[path.len - 1u] != '/') {
        return false;
    }
    for (uint32_t idx = 0; idx < site->never_count; idx++) {
        if (desksite_starts_with(desksite_path_str(&site->never[idx]), path)) {
            return true;
        }
    }
    return false;
}

static bool desksite_names_a_host(core_str_t path) {
    size_t start = 1u;
    for (size_t idx = 1u; idx <= path.len; idx++) {
        size_t bad_at = 0;
        if (idx < path.len && path.ptr[idx] != '/') {
            continue;
        }
        if (deskaddress_host((core_str_t){path.ptr + start, idx - start}, &bad_at) == DESKADDRESS_GOOD) {
            return true;
        }
        start = idx + 1u;
    }
    return false;
}

static bool desksite_path_listed(const desksite_t *site, core_str_t path) {
    bool only_exact = desksite_names_a_host(path);
    for (uint32_t idx = 0; idx < site->path_count; idx++) {
        core_str_t entry = desksite_path_str(&site->paths[idx]);
        if (core_str_eq(path, entry) || (!only_exact && deskaddress_path_matches(path, entry))) {
            return true;
        }
    }
    return false;
}

desksite_path_verdict desksite_judge_path(const desksite_t *site, core_str_t path) {
    desksite_normal_t normal;
    if (site == NULL || !desksite_normalise(path, &normal)) {
        return DESKSITE_PATH_NOT_NORMAL;
    }
    core_str_t text = {normal.text, normal.len};
    for (uint32_t idx = 0; idx < site->never_count; idx++) {
        if (desksite_path_meets_never(text, desksite_path_str(&site->never[idx]))) {
            return DESKSITE_PATH_NEVER;
        }
    }
    return desksite_path_listed(site, text) ? DESKSITE_PATH_ALLOWED : DESKSITE_PATH_NOT_LISTED;
}
