#include "lib/fmt/deskplan/address/deskaddress.h"

typedef struct deskaddress_scan_t {
    core_str_t before_last;
    core_str_t last;
    size_t count;
} deskaddress_scan_t;

enum {
    DESKADDRESS_LABELS_LEAST = 2,
    DESKADDRESS_COUNTRY_LETTERS = 2,
    DESKADDRESS_WILDCARD_BYTES = sizeof "*." - 1
};

static const char *const deskaddress_public_words[] = {
    "co",
    "com",
    "net",
    "org",
    "gov",
    "edu",
    "ac",
};

static bool deskaddress_is_letter(unsigned char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool deskaddress_label_valid(core_str_t label) {
    if (label.len == 0 || label.len > (size_t)DESKADDRESS_LABEL_MAX) {
        return false;
    }
    if (label.ptr[0] == '-' || label.ptr[label.len - 1u] == '-') {
        return false;
    }
    for (size_t idx = 0; idx < label.len; idx++) {
        unsigned char byte = (unsigned char)label.ptr[idx];
        if (!deskaddress_is_letter(byte) && !(byte >= '0' && byte <= '9') && byte != '-') {
            return false;
        }
    }
    return true;
}

static bool deskaddress_scan(core_str_t host, size_t *bad_at, deskaddress_scan_t *scan) {
    size_t start = *bad_at;
    for (size_t idx = start; idx <= host.len; idx++) {
        if (idx < host.len && host.ptr[idx] != '.') {
            continue;
        }
        core_str_t label = {host.ptr + start, idx - start};
        *bad_at = start;
        if (!deskaddress_label_valid(label)) {
            return false;
        }
        scan->before_last = scan->last;
        scan->last = label;
        scan->count++;
        start = idx + 1u;
    }
    *bad_at = 0;
    return true;
}

static bool deskaddress_ends_in_letters(const deskaddress_scan_t *scan) {
    for (size_t idx = 0; idx < scan->last.len; idx++) {
        if (!deskaddress_is_letter((unsigned char)scan->last.ptr[idx])) {
            return false;
        }
    }
    return scan->last.len >= DESKADDRESS_COUNTRY_LETTERS;
}

static bool deskaddress_is_public_end(const deskaddress_scan_t *scan) {
    if (scan->count != DESKADDRESS_LABELS_LEAST || scan->last.len != DESKADDRESS_COUNTRY_LETTERS) {
        return false;
    }
    for (size_t idx = 0; idx < sizeof deskaddress_public_words / sizeof deskaddress_public_words[0]; idx++) {
        if (core_str_eq(scan->before_last, core_str_from_cstr(deskaddress_public_words[idx]))) {
            return true;
        }
    }
    return false;
}

static bool deskaddress_length_valid(core_str_t host) {
    return host.ptr != NULL && host.len >= (size_t)DESKADDRESS_HOST_MIN && host.len <= (size_t)DESKADDRESS_HOST_MAX;
}

deskaddress_verdict deskaddress_host(core_str_t host, size_t *bad_at) {
    deskaddress_scan_t scan = {{NULL, 0}, {NULL, 0}, 0};
    *bad_at = 0;
    if (!deskaddress_length_valid(host) || !deskaddress_scan(host, bad_at, &scan)) {
        return DESKADDRESS_BAD_HOST;
    }
    return scan.count >= DESKADDRESS_LABELS_LEAST && deskaddress_ends_in_letters(&scan) ? DESKADDRESS_GOOD : DESKADDRESS_BAD_HOST;
}

bool deskaddress_is_wildcard(core_str_t pattern) {
    return core_str_starts_with(pattern, core_str_from_cstr("*."));
}

deskaddress_verdict deskaddress_host_pattern(core_str_t pattern, size_t *bad_at) {
    deskaddress_scan_t scan = {{NULL, 0}, {NULL, 0}, 0};
    if (!deskaddress_is_wildcard(pattern)) {
        return deskaddress_host(pattern, bad_at);
    }
    *bad_at = DESKADDRESS_WILDCARD_BYTES;
    if (!deskaddress_scan(pattern, bad_at, &scan)) {
        return pattern.len == DESKADDRESS_WILDCARD_BYTES ? DESKADDRESS_BAD_WILDCARD : DESKADDRESS_BAD_HOST;
    }
    if (scan.count < DESKADDRESS_LABELS_LEAST) {
        return DESKADDRESS_BAD_WILDCARD;
    }
    if (!deskaddress_length_valid(pattern) || !deskaddress_ends_in_letters(&scan)) {
        return DESKADDRESS_BAD_HOST;
    }
    return deskaddress_is_public_end(&scan) ? DESKADDRESS_BAD_WILDCARD : DESKADDRESS_GOOD;
}

bool deskaddress_is_test_host(core_str_t host) {
    core_str_t tail = core_str_from_cstr(".test.example");
    if (host.len <= tail.len) {
        return false;
    }
    return core_str_eq((core_str_t){host.ptr + (host.len - tail.len), tail.len}, tail);
}
