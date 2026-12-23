#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/pagetree/pagetree.h"

enum {
    PAGETREE_UFUZZ_CAP = 8192
};

static char pagetree_ufuzz_url[PAGETREE_UFUZZ_CAP];
static char pagetree_ufuzz_arg[PAGETREE_UFUZZ_CAP];

static bool pagetree_ufuzz_bytes_bad(core_str_t url) {
    for (size_t index = 0u; index < url.len; index++) {
        unsigned char byte = (unsigned char)url.ptr[index];
        if (byte <= 0x20u || byte >= 0x7Fu || byte == (unsigned char)'\\') {
            return true;
        }
    }
    return false;
}

static bool pagetree_ufuzz_has_bad_host_char(core_str_t host) {
    for (size_t index = 0u; index < host.len; index++) {
        unsigned char byte = (unsigned char)host.ptr[index];
        bool ok_digit = byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
        bool ok_lower = byte >= (unsigned char)'a' && byte <= (unsigned char)'z';
        bool ok_punct = byte == (unsigned char)'-' || byte == (unsigned char)'.';
        if (!ok_digit && !ok_lower && !ok_punct) {
            return true;
        }
    }
    return false;
}

static void pagetree_ufuzz_check_match(core_str_t url, core_str_t host) {
    if (pagetree_ufuzz_bytes_bad(url) || pagetree_ufuzz_has_bad_host_char(host)) {
        abort();
    }
    core_str_t http_prefix = core_str_from_cstr("http://");
    core_str_t https_prefix = core_str_from_cstr("https://");
    if (core_str_starts_with(url, http_prefix)) {
        core_str_t suffix = core_str_from_cstr(".test.example");
        if (host.len <= suffix.len) {
            abort();
        }
        core_str_t tail = {host.ptr + host.len - suffix.len, suffix.len};
        if (!core_str_eq(tail, suffix)) {
            abort();
        }
    } else if (!core_str_starts_with(url, https_prefix)) {
        abort();
    }
}

static void pagetree_ufuzz_check_exact(core_str_t url, core_str_t arg) {
    size_t pos = core_str_find(url, arg);
    if (pos == CORE_NPOS) {
        abort();
    }
    size_t after = pos + arg.len;
    if (after < url.len && url.ptr[after] != '?' && url.ptr[after] != '#') {
        if (core_str_find((core_str_t){url.ptr + after, url.len - after}, arg) == CORE_NPOS) {
            abort();
        }
    }
}

static void pagetree_ufuzz_check_path(core_str_t url, core_str_t arg) {
    if (!pagetree_url_path_starts(url, arg)) {
        return;
    }
    if (pagetree_ufuzz_bytes_bad(url) || arg.len == 0u || arg.ptr[0] != '/') {
        abort();
    }
    if (arg.ptr[arg.len - 1u] != '/') {
        pagetree_ufuzz_check_exact(url, arg);
    }
}

static size_t pagetree_ufuzz_clamp(size_t value) {
    return value < (size_t)PAGETREE_UFUZZ_CAP ? value : (size_t)PAGETREE_UFUZZ_CAP;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0u) {
        return 0;
    }
    size_t payload_len = size - 1u;
    size_t split = (size_t)data[0] % (payload_len + 1u);
    size_t url_len = pagetree_ufuzz_clamp(split);
    size_t arg_len = pagetree_ufuzz_clamp(payload_len - split);
    if (url_len > 0u) {
        memcpy(pagetree_ufuzz_url, data + 1u, url_len);
    }
    if (arg_len > 0u) {
        memcpy(pagetree_ufuzz_arg, data + 1u + split, arg_len);
    }
    core_str_t url = {pagetree_ufuzz_url, url_len};
    core_str_t arg = {pagetree_ufuzz_arg, arg_len};
    if (pagetree_url_host_is(url, arg)) {
        pagetree_ufuzz_check_match(url, arg);
    }
    pagetree_ufuzz_check_path(url, arg);
    return 0;
}
