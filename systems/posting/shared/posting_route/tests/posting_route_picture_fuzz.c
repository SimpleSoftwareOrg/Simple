#include <stdlib.h>
#include <string.h>

#include "systems/posting/shared/posting_route/posting_route.h"

static posting_route_table fuzz_picture_table;
static posting_route_address fuzz_picture_sent;

static core_str_t fuzz_picture_piece(core_str_t *rest, size_t want) {
    size_t len = want < rest->len ? want : rest->len;
    core_str_t piece = {rest->ptr, len};
    rest->ptr += len;
    rest->len -= len;
    return piece;
}

static bool fuzz_picture_star(core_str_t prefix) {
    return prefix.ptr[prefix.len - 1u] != '/' && memchr(prefix.ptr, '*', prefix.len) != NULL;
}

static bool fuzz_picture_right(const posting_route_picture *picture, core_str_t prefix) {
    size_t len = fuzz_picture_sent.len;
    bool stored = len == picture->stored.len && memcmp(fuzz_picture_sent.text, picture->stored.ptr, len) == 0;
    if (len > sizeof fuzz_picture_sent.text) return false;
    if (stored) return true;
    if (prefix.len == 0 || picture->base.len == 0) return false;
    if (len != picture->stored.len + prefix.len - (fuzz_picture_star(prefix) ? 1u : 0u)) return false;
    return memcmp(fuzz_picture_sent.text, picture->stored.ptr, picture->base.len) == 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t rest = {NULL, 0};
    core_str_t prefix;
    posting_route_picture picture;
    const void *bytes = data + 3;
    if (size < 4) return 0;
    rest = (core_str_t){bytes, size - 3};
    memset(&fuzz_picture_table, 0, sizeof fuzz_picture_table);
    prefix = fuzz_picture_piece(&rest, data[1]);
    if (!posting_route_take_prefix(&fuzz_picture_table, data[0], prefix)) return 0;
    picture.stored = rest;
    picture.base = (core_str_t){rest.ptr, data[2] < rest.len ? data[2] : rest.len};
    if (!posting_route_outgoing(&fuzz_picture_table, data[0], &picture, &fuzz_picture_sent)) {
        if (fuzz_picture_sent.len != 0) abort();
        return 0;
    }
    if (!fuzz_picture_right(&picture, prefix)) abort();
    return 0;
}
