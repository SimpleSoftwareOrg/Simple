#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"

enum { KNOWHOW_COLUMNS_SNIPPET_ROOM = 128 };

static void knowhow_columns_put_snippet(rows *builder, core_str_t slice, core_str_t needle) {
    char storage[KNOWHOW_COLUMNS_SNIPPET_ROOM];
    core_buf_t buffer;
    uint32_t start = 0;
    uint32_t finish = 0;
    if (!knowhow_columns_span(slice, needle, &start, &finish) || !core_buf_init(&buffer, storage, sizeof storage)) return;
    if (start > 0u) core_buf_put_str(&buffer, core_str_from_cstr("..."));
    core_buf_put_str(&buffer, (core_str_t){slice.ptr + start, finish - start});
    if (finish < slice.len) core_buf_put_str(&buffer, core_str_from_cstr("..."));
    rows_text_masked(builder, KNOWHOW_COLUMNS_KEY_SNIPPET, core_buf_str(&buffer), ROWS_MASK_SPACE);
}

void knowhow_columns_put_hit(rows *builder, const knowhow_columns_hit *hit) {
    if (builder == NULL || hit == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_FOUND);
    knowhow_columns_put_head(builder, hit->article, hit->has_text != 0u, hit->title);
    rows_unsigned(builder, KNOWHOW_COLUMNS_KEY_HITS, hit->hits);
    if (hit->has_text != 0u) knowhow_columns_put_snippet(builder, hit->slice, hit->needle);
}
