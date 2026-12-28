#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/face/waits/waits.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { WAITS_FUZZ_BYTES = 65488 };

static unsigned char waits_fuzz_src[WAITS_FUZZ_BYTES];
static unsigned char waits_fuzz_out[WAITS_FUZZ_BYTES];

typedef struct waits_fuzz_state {
    uint32_t count;
    uint32_t rest;
} waits_fuzz_state;

static void waits_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void waits_fuzz_fill_src(rows *builder, const void *subject) {
    const waits_fuzz_state *state = subject;
    for (uint32_t index = 0u; index < state->count; index++) {
        rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_PAGE);
        rows_unsigned_data(builder, KNOWHOW_COLUMNS_KEY_ID, (uint64_t)index + 1u);
    }
    rows_rest(builder, KNOWHOW_COLUMNS_SHAPE_PAGE, state->rest);
}

static void waits_fuzz_join(rows *builder, const void *subject) {
    waits_fill(builder, subject);
}

static void waits_fuzz_verify(uint32_t out_bytes) {
    rows_data data;
    rows_place outer = {0};
    rows_place found = {0};
    uint32_t count = 0u;
    waits_fuzz_require(rows_data_open(&data, waits_fuzz_out, out_bytes, &waits_table));
    waits_fuzz_require(!rows_data_unnamed(&data, &found));
    while (rows_data_next(&data, &outer)) count += 1u;
    waits_fuzz_require(count <= 1u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    rows_data source;
    uint32_t src_bytes = 0u;
    uint32_t out_bytes = 0u;
    uint8_t flags = size > 0u ? data[0] : 0u;
    bool open_ok = false;
    if ((flags & 1u) == 0u && size > 1u) {
        size_t copy = size - 1u;
        if (copy > sizeof waits_fuzz_src) copy = sizeof waits_fuzz_src;
        memcpy(waits_fuzz_src, data + 1u, copy);
        src_bytes = (uint32_t)copy;
    } else if (size > 2u) {
        waits_fuzz_state state = {.count = data[1] % 64u, .rest = size > 3u ? (data[2] % 10u) : 0u};
        rows_reply src_reply = {.fill = waits_fuzz_fill_src, .subject = &state};
        (void)rows_collect(&src_reply, waits_fuzz_src, sizeof waits_fuzz_src, &src_bytes);
    }
    open_ok = rows_data_open(&source, waits_fuzz_src, src_bytes, &knowhow_keep_page_table);
    waits_ask ask = {.articles = open_ok ? &source : NULL, .articles_read = (flags & 2u) != 0u};
    rows_reply out_reply = {.fill = waits_fuzz_join, .subject = &ask};
    waits_fuzz_require(rows_collect(&out_reply, waits_fuzz_out, sizeof waits_fuzz_out, &out_bytes));
    waits_fuzz_verify(out_bytes);
    return 0;
}
