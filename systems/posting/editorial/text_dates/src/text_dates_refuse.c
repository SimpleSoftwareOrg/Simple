#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

static bool text_dates_time_word_at(text_dates_ctx *ctx, size_t pos) {
    static const char *const words[] = {
        "\xD1\x87\xD0\xB0\xD1\x81\xD0\xBE\xD0\xB2\xD0\xB5",
        "\xD1\x87\xD0\xB0\xD1\x81\xD0\xB0",
        "\xD1\x87\xD0\xB0\xD1\x81",
        "\xD1\x87",
        "hours",
        "hour",
        "h",
    };
    size_t count = sizeof words / sizeof words[0];
    for (size_t idx = 0u; idx < count; idx++) {
        size_t end = 0u;
        if (text_dates_match_word(ctx, pos, words[idx], &end)) {
            return true;
        }
    }
    return false;
}

static bool text_dates_price_word_at(text_dates_ctx *ctx, size_t pos) {
    static const char *const words[] = {
        "euro",
        "eur",
        "bgn",
        "lv",
        "\xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE",
        "\xD0\xBB\xD0\xB2",
    };
    size_t count = sizeof words / sizeof words[0];
    for (size_t idx = 0u; idx < count; idx++) {
        size_t end = 0u;
        if (text_dates_match_word(ctx, pos, words[idx], &end)) {
            return true;
        }
    }
    return false;
}

static bool text_dates_time_after(text_dates_ctx *ctx, size_t pos) {
    size_t cursor = text_dates_skip_space(ctx, pos);
    if (cursor >= ctx->text.len) return false;
    return text_dates_time_word_at(ctx, cursor);
}

static bool text_dates_price_after(text_dates_ctx *ctx, size_t pos) {
    size_t cursor = text_dates_skip_space(ctx, pos);
    if (cursor >= ctx->text.len) return false;
    if (text_dates_byte(ctx, cursor) == '%') return true;
    uint32_t point = 0u;
    size_t width = 0u;
    if (text_dates_decode(ctx, cursor, &point, &width) && text_dates_is_currency_point(point)) return true;
    return text_dates_price_word_at(ctx, cursor);
}

bool text_dates_refused_after(text_dates_ctx *ctx, size_t pos) {
    return text_dates_time_after(ctx, pos) || text_dates_price_after(ctx, pos);
}
