#include "apps/club/face/night/src/night_internal.h"
#include "lib/base/core/buf.h"

typedef struct night_emit_side {
    const char *found;
    const char *day;
    const char *way;
} night_emit_side;

static void night_emit_put_side(rows *builder, const night_ctx *ctx, night_slot slot, night_emit_side side) {
    char link_digits[ROWS_DIGITS_BYTES];
    char day_digits[ROWS_DIGITS_BYTES];
    char words[NIGHT_SIDE_BYTES];
    core_buf_t out;
    core_str_t link = night_read_cell(ctx, slot, side.found, link_digits);
    core_str_t day = night_read_cell(ctx, slot, side.day, day_digits);
    if (link.len == 0 || !core_buf_init(&out, words, sizeof words)) return;
    core_buf_put_str(&out, core_str_from_cstr(side.way));
    core_buf_put_str(&out, day);
    rows_begin(builder, NIGHT_SHAPE_SIDE);
    rows_text_data(builder, NIGHT_KEY_ROW, core_str_from_cstr(side.found));
    rows_text_data(builder, NIGHT_KEY_LINK, link);
    rows_text_data(builder, NIGHT_KEY_TEXT, core_buf_str(&out));
}

void night_emit_sides(rows *builder, const night_ctx *ctx, night_slot slot) {
    night_emit_put_side(builder, ctx, slot, (night_emit_side){"found_earlier", "earlier_words", "Before: "});
    night_emit_put_side(builder, ctx, slot, (night_emit_side){"found_later", "later_words", "After: "});
}
