#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/face/waits/waits.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { WAITS_FUZZ_BYTES = 65488, WAITS_FUZZ_POST_SHAPE = 1 };

static const rows_field waits_fuzz_post_cols[2] = {
    {.name = "id", .shape = WAITS_FUZZ_POST_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = WAITS_FUZZ_POST_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS,
     .label = "Waiting", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};
static const rows_table waits_fuzz_post_table = {
    .columns = waits_fuzz_post_cols, .shape = WAITS_FUZZ_POST_SHAPE, .column_count = 2};

static unsigned char waits_fuzz_src[WAITS_FUZZ_BYTES];
static unsigned char waits_fuzz_post_src[WAITS_FUZZ_BYTES];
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

static void waits_fuzz_fill_post(rows *builder, const void *subject) {
    const uint8_t *flag = subject;
    if (*flag == 0u) return;
    rows_begin(builder, WAITS_FUZZ_POST_SHAPE);
    rows_text_data(builder, 1u, core_str_from_cstr("waiting"));
    rows_text_data(builder, 2u, core_str_from_cstr(*flag == 1u ? "1 post is waiting" : "3 posts are waiting"));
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

static void waits_fuzz_fill_articles_buf(const uint8_t *data, size_t size, uint8_t flags, uint32_t *src_bytes) {
    if ((flags & 1u) == 0u && size > 1u) {
        size_t copy = size - 1u;
        if (copy > sizeof waits_fuzz_src) copy = sizeof waits_fuzz_src;
        memcpy(waits_fuzz_src, data + 1u, copy);
        *src_bytes = (uint32_t)copy;
    } else if (size > 2u) {
        waits_fuzz_state state = {.count = data[1] % 64u, .rest = size > 3u ? (data[2] % 10u) : 0u};
        rows_reply src_reply = {.fill = waits_fuzz_fill_src, .subject = &state};
        (void)rows_collect(&src_reply, waits_fuzz_src, sizeof waits_fuzz_src, src_bytes);
    }
}

static void waits_fuzz_fill_posts_buf(const uint8_t *data, size_t size, uint8_t flags, uint32_t *post_bytes) {
    uint8_t post_kind = size > 4u ? (data[4] % 3u) : 0u;
    if ((flags & 4u) == 0u && size > 1u) {
        size_t copy = size - 1u;
        if (copy > sizeof waits_fuzz_post_src) copy = sizeof waits_fuzz_post_src;
        memcpy(waits_fuzz_post_src, data + 1u, copy);
        *post_bytes = (uint32_t)copy;
    } else {
        rows_reply post_reply = {.fill = waits_fuzz_fill_post, .subject = &post_kind};
        (void)rows_collect(&post_reply, waits_fuzz_post_src, sizeof waits_fuzz_post_src, post_bytes);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    rows_data source;
    rows_data posts;
    uint32_t src_bytes = 0u;
    uint32_t post_bytes = 0u;
    uint32_t out_bytes = 0u;
    uint8_t flags = size > 0u ? data[0] : 0u;
    bool open_ok;
    bool post_ok;
    waits_fuzz_fill_articles_buf(data, size, flags, &src_bytes);
    waits_fuzz_fill_posts_buf(data, size, flags, &post_bytes);
    open_ok = rows_data_open(&source, waits_fuzz_src, src_bytes, &knowhow_keep_page_table);
    post_ok = rows_data_open(&posts, waits_fuzz_post_src, post_bytes, &waits_fuzz_post_table);
    waits_ask ask = {.articles = open_ok ? &source : NULL, .posts = post_ok ? &posts : NULL,
                     .articles_read = (flags & 2u) != 0u, .posts_read = (flags & 8u) != 0u};
    rows_reply out_reply = {.fill = waits_fuzz_join, .subject = &ask};
    waits_fuzz_require(rows_collect(&out_reply, waits_fuzz_out, sizeof waits_fuzz_out, &out_bytes));
    waits_fuzz_verify(out_bytes);
    return 0;
}
