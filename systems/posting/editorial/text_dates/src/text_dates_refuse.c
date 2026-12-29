#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

#include <string.h>

static const char *const TEXT_DATES_TIME_WORDS[] = {
    "\xD1\x87\xD0\xB0\xD1\x81\xD0\xBE\xD0\xB2\xD0\xB5",
    "\xD1\x87\xD0\xB0\xD1\x81\xD0\xB0",
    "\xD1\x87\xD0\xB0\xD1\x81",
    "\xD1\x87",
    "hours",
    "hour",
    "h",
};

static const char *const TEXT_DATES_AMOUNT_WORDS[] = {
    "euro",
    "eur",
    "bgn",
    "lv",
    "usd",
    "gbp",
    "dollar",
    "dollars",
    "percent",
    "l",
    "litre",
    "litres",
    "liter",
    "liters",
    "ml",
    "cl",
    "kg",
    "km",
    "\xD0\xB5\xD0\xB2\xD1\x80\xD0\xBE",
    "\xD0\xBB\xD0\xB2",
    "\xD0\xBB\xD0\xB5\xD0\xB2\xD0\xB0",
    "\xD0\xBF\xD1\x80\xD0\xBE\xD1\x86\xD0\xB5\xD0\xBD\xD1\x82\xD0\xB0",
    "\xD0\xBB",
    "\xD0\xBB\xD0\xB8\xD1\x82\xD1\x8A\xD1\x80",
    "\xD0\xBB\xD0\xB8\xD1\x82\xD1\x80\xD0\xB0",
    "\xD0\xBC\xD0\xBB",
    "\xD0\xBA\xD0\xB3",
    "\xD0\xBA\xD0\xBC",
};

static const char *const TEXT_DATES_CLOCK_HALVES[] = {
    "am",
    "pm",
    "a.m",
    "p.m",
};

static const char *const TEXT_DATES_VERBS_AFTER_MAY[] = {
    "enter",
    "come",
    "be",
    "have",
    "bring",
    "stay",
    "go",
    "join",
    "not",
    "still",
    "also",
    "only",
};

static const char *const TEXT_DATES_VERBS_AFTER_MAI[] = {
    "\xD1\x89\xD0\xB5",
    "\xD1\x81\xD0\xB0",
    "\xD0\xB5",
    "\xD0\xBD\xD0\xB5",
    "\xD0\xB8\xD0\xBC\xD0\xB0",
    "\xD0\xBD\xD1\x8F\xD0\xBC\xD0\xB0",
    "\xD1\x81\xD0\xBC\xD0\xB5",
    "\xD1\x81\xD1\x82\xD0\xB5",
    "\xD1\x81\xD1\x8A\xD0\xBC",
};

static const char *const TEXT_DATES_COUNTING_WORDS[] = {
    "\xD0\xBC\xD0\xB0\xD1\x81\xD0\xB0",
    "\xD1\x81\xD0\xB0\xD0\xBC\xD0\xBE",
    "\xD0\xBF\xD0\xBE\xD0\xBD\xD0\xB5",
    "\xD0\xBE\xD1\x89\xD0\xB5",
    "\xD0\xBE\xD0\xBA\xD0\xBE\xD0\xBB\xD0\xBE",
    "\xD0\xBD\xD0\xB0\xD0\xB4",
    "\xD0\xBF\xD0\xBE\xD0\xB4",
};

static bool text_dates_word_in(text_dates_ctx *ctx, size_t pos, const char *const *words, size_t count) {
    if (pos >= ctx->text.len) return false;
    for (size_t idx = 0u; idx < count; idx++) {
        size_t end = 0u;
        if (text_dates_match_word(ctx, pos, words[idx], &end)) return true;
    }
    return false;
}

static bool text_dates_time_after(text_dates_ctx *ctx, size_t pos) {
    size_t cursor = text_dates_skip_space(ctx, pos);
    return text_dates_word_in(ctx, cursor, TEXT_DATES_TIME_WORDS,
                              sizeof TEXT_DATES_TIME_WORDS / sizeof TEXT_DATES_TIME_WORDS[0]);
}

static bool text_dates_price_after(text_dates_ctx *ctx, size_t pos) {
    size_t cursor = text_dates_skip_space(ctx, pos);
    if (cursor >= ctx->text.len) return false;
    if (text_dates_byte(ctx, cursor) == '%') return true;
    uint32_t point = 0u;
    size_t width = 0u;
    if (text_dates_decode(ctx, cursor, &point, &width) && text_dates_is_currency_point(point)) return true;
    return text_dates_word_in(ctx, cursor, TEXT_DATES_AMOUNT_WORDS,
                              sizeof TEXT_DATES_AMOUNT_WORDS / sizeof TEXT_DATES_AMOUNT_WORDS[0]);
}

bool text_dates_refused_after(text_dates_ctx *ctx, size_t pos) {
    return text_dates_time_after(ctx, pos) || text_dates_price_after(ctx, pos);
}

bool text_dates_clock_half_after(text_dates_ctx *ctx, size_t pos) {
    return text_dates_word_in(ctx, text_dates_skip_space(ctx, pos), TEXT_DATES_CLOCK_HALVES,
                              sizeof TEXT_DATES_CLOCK_HALVES / sizeof TEXT_DATES_CLOCK_HALVES[0]);
}

static bool text_dates_word_before(text_dates_ctx *ctx, size_t pos, const char *word) {
    const size_t length = strlen(word);
    if (pos < length + 1u || text_dates_byte(ctx, pos - 1u) != ' ') return false;
    const size_t start = pos - 1u - length;
    size_t end = 0u;
    return text_dates_match_word(ctx, start, word, &end) && text_dates_left_ok(ctx, start);
}

static bool text_dates_is_counted(text_dates_ctx *ctx, size_t day_start) {
    const size_t count = sizeof TEXT_DATES_COUNTING_WORDS / sizeof TEXT_DATES_COUNTING_WORDS[0];
    for (size_t idx = 0u; idx < count; idx++) {
        if (text_dates_word_before(ctx, day_start, TEXT_DATES_COUNTING_WORDS[idx])) return true;
    }
    return false;
}

bool text_dates_may_is_verb(text_dates_ctx *ctx, size_t day_start, const text_dates_month *month) {
    if (month->month != TEXT_DATES_MAY) return false;
    const size_t next = text_dates_skip_space(ctx, month->end);
    if (next == month->end) return false;
    if (text_dates_byte(ctx, month->start) == 'm') {
        return !text_dates_word_before(ctx, day_start, "on") &&
               text_dates_word_in(ctx, next, TEXT_DATES_VERBS_AFTER_MAY,
                                  sizeof TEXT_DATES_VERBS_AFTER_MAY / sizeof TEXT_DATES_VERBS_AFTER_MAY[0]);
    }
    return text_dates_word_in(ctx, next, TEXT_DATES_VERBS_AFTER_MAI,
                              sizeof TEXT_DATES_VERBS_AFTER_MAI / sizeof TEXT_DATES_VERBS_AFTER_MAI[0]) &&
           text_dates_is_counted(ctx, day_start);
}
