#include "systems/posting/editorial/text_look/src/text_look_internal.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

enum { TEXT_LOOK_DASH_BYTES = 3 };

static bool text_look_dash_right_ok(text_look_ctx *ctx, size_t cur) {
    uint32_t point = 0u;
    while (cur < ctx->valid_len) {
        size_t next_w = text_look_decode(ctx->bytes, ctx->valid_len, cur, &point);
        ctx->out->looks += 1u;
        if (next_w == 0u) return false;
        if (point == '\n' || point == '\r') return true;
        if (!text_look_is_horiz_space(ctx->bytes + cur, next_w, point)) {
            return text_rules_is_word_cp(point) && !(ctx->last_is_digit != 0u && point >= '0' && point <= '9');
        }
        cur += next_w;
    }
    return true;
}

bool text_look_match_dash(text_look_ctx *ctx, size_t pos, size_t *out_end) {
    uint32_t point = 0u;
    size_t width = text_look_decode(ctx->bytes, ctx->valid_len, pos, &point);
    if (width != TEXT_LOOK_DASH_BYTES || point < TEXT_LOOK_EN_DASH || point > TEXT_LOOK_HORIZONTAL_BAR) return false;
    if (ctx->has_left == 0u || !text_look_dash_right_ok(ctx, pos + width)) return false;
    *out_end = pos + width;
    return true;
}
