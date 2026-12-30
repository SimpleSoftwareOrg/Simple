#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/screendiff/screendiff.h"

enum { INPUT_BYTES = 4096, ARENA_BYTES = 1048576, OUT_BYTES = 32768 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void screendiff_require(bool holds) {
    if (!holds) abort();
}

static uint32_t screendiff_count(core_str_t before, core_str_t after, bool page) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char room[ARENA_BYTES];
    static char told[OUT_BYTES];
    static screendiff found;
    const screendiff_ask ask = {.before = before, .after = after, .page = page};
    core_arena_t arena;
    core_buf_t out;
    CORE_ARENA_START(&arena, room);
    CORE_BUF_START(&out, told);
    bool good = screendiff_read(&ask, &arena, &found);
    screendiff_require(core_arena_used(&arena) == 0);
    screendiff_require(good || found.count == 0);
    screendiff_require(found.weighty <= found.count && screendiff_shown(&found) <= SCREENDIFF_LINES);
    screendiff_tell(&found, &out);
    screendiff_require(!core_buf_overflow(&out));
    return found.count;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {(const char *)data, size};
    core_str_t before = text;
    core_str_t after = {NULL, 0};
    if (size > INPUT_BYTES) return 0;
    if (!core_str_split_once(text, core_str_from_cstr("\n"), &before, &after)) after = text;
    for (uint32_t kind = 0; kind < 2; kind++) {
        (void)screendiff_count(before, after, kind == 1);
        screendiff_require(screendiff_count(before, before, kind == 1) == 0);
    }
    return 0;
}
