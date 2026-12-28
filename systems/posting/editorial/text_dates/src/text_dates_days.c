#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

text_dates_scan text_dates_read_digits(text_dates_ctx *ctx, size_t pos, uint32_t limit) {
    text_dates_scan scan = {.end = pos};
    while (scan.count < limit) {
        uint8_t byte = text_dates_byte(ctx, scan.end);
        if (!text_dates_is_digit(byte)) {
            break;
        }
        uint32_t digit = (uint32_t)byte - 0x30u;
        scan.value = scan.value * 10u + digit;
        scan.count += 1u;
        scan.end += 1u;
    }
    return scan;
}

bool text_dates_num_ok(text_dates_ctx *ctx, const text_dates_scan *scan, uint32_t low, uint32_t high) {
    if (scan->count == 0u) {
        return false;
    }
    if (text_dates_is_digit(text_dates_byte(ctx, scan->end))) {
        return false;
    }
    return scan->value >= low && scan->value <= high;
}

static bool text_dates_ascii_suffix_ok(uint32_t day, uint32_t kind) {
    uint32_t rest = day % 100u;
    if (rest >= 11u && rest <= 13u) {
        return kind == 4u;
    }
    rest = day % 10u;
    if (rest == 1u) {
        return kind == 1u;
    }
    if (rest == 2u) {
        return kind == 2u;
    }
    if (rest == 3u) {
        return kind == 3u;
    }
    return kind == 4u;
}

static bool text_dates_bg_suffix_ok(uint32_t day, uint32_t kind) {
    const uint32_t rest = day % 10u;
    if (day >= 11u && day <= 19u) return kind == 3u;
    if (rest == 1u) return kind == 1u;
    if (rest == 2u) return kind == 2u;
    if (rest == 7u || rest == 8u) return kind == 3u || kind == 4u;
    return kind == 3u;
}

static uint32_t text_dates_ascii_ordinal(text_dates_ctx *ctx, size_t pos, size_t *end) {
    static const char *const suffixes[] = {"st", "nd", "rd", "th"};
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        size_t suffix_end = 0u;
        if (text_dates_match_word(ctx, pos, suffixes[idx], &suffix_end)) {
            *end = suffix_end;
            return idx + 1u;
        }
    }
    return 0u;
}

static uint32_t text_dates_bg_ordinal(text_dates_ctx *ctx, size_t pos, size_t *end) {
    static const char *const suffixes[] = {
        "\xD0\xB2\xD0\xB8",
        "\xD1\x80\xD0\xB8",
        "\xD1\x82\xD0\xB8",
        "\xD0\xBC\xD0\xB8",
    };
    size_t cursor = pos;
    if (text_dates_byte(ctx, cursor) == '-') {
        cursor += 1u;
    }
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        size_t suffix_end = 0u;
        if (text_dates_match_word(ctx, cursor, suffixes[idx], &suffix_end)) {
            *end = suffix_end;
            return idx + 1u;
        }
    }
    return 0u;
}

static size_t text_dates_day_ordinal(text_dates_ctx *ctx, size_t token_end, uint32_t day_value) {
    uint8_t next = text_dates_byte(ctx, token_end);
    size_t suffix_end = 0u;
    if (text_dates_is_ascii_alpha(next)) {
        uint32_t kind = text_dates_ascii_ordinal(ctx, token_end, &suffix_end);
        if (kind == 0u) return token_end;
        if (!text_dates_ascii_suffix_ok(day_value, kind)) return 0u;
        return suffix_end;
    }
    if (next == '-' || next == 0xD0u || next == 0xD1u) {
        uint32_t kind = text_dates_bg_ordinal(ctx, token_end, &suffix_end);
        if (kind == 0u) return token_end;
        if (!text_dates_bg_suffix_ok(day_value, kind)) return 0u;
        return suffix_end;
    }
    return token_end;
}

size_t text_dates_parse_day_token(text_dates_ctx *ctx, size_t pos, uint32_t *day) {
    text_dates_scan scan = text_dates_read_digits(ctx, pos, 2u);
    if (!text_dates_num_ok(ctx, &scan, 1u, TEXT_DATES_DAY_MAX)) {
        return 0u;
    }
    size_t token_end = text_dates_day_ordinal(ctx, scan.end, scan.value);
    if (token_end == 0u) {
        return 0u;
    }
    *day = scan.value;
    return token_end;
}

bool text_dates_year_accept(const text_dates_scan *scan, uint32_t *year) {
    if (scan->count != 2u && scan->count != 4u) {
        return false;
    }
    if (scan->count == 2u) {
        *year = 2000u + scan->value;
        return true;
    }
    if (scan->value < (uint32_t)TEXT_DATES_YEAR_MIN || scan->value > (uint32_t)TEXT_DATES_YEAR_MAX) {
        return false;
    }
    *year = scan->value;
    return true;
}

static text_dates_year_status text_dates_year_digits(const text_dates_scan *scan, uint32_t *year) {
    if (scan->count != 4u) return TEXT_DATES_YEAR_NONE;
    if (!text_dates_year_accept(scan, year)) return TEXT_DATES_YEAR_BAD;
    return TEXT_DATES_YEAR_OK;
}

text_dates_year_status text_dates_parse_year(text_dates_ctx *ctx, size_t pos, uint32_t *year, size_t *end) {
    if (!text_dates_is_digit(text_dates_byte(ctx, pos))) return TEXT_DATES_YEAR_NONE;
    text_dates_scan scan = text_dates_read_digits(ctx, pos, 4u);
    if (text_dates_is_digit(text_dates_byte(ctx, scan.end))) return TEXT_DATES_YEAR_BAD;
    uint32_t value = 0u;
    text_dates_year_status status = text_dates_year_digits(&scan, &value);
    if (status != TEXT_DATES_YEAR_OK) return status;
    if (text_dates_byte(ctx, scan.end) == '.' && text_dates_is_digit(text_dates_byte(ctx, scan.end + 1u))) {
        return TEXT_DATES_YEAR_NONE;
    }
    *year = value;
    *end = scan.end;
    return TEXT_DATES_YEAR_OK;
}

static bool text_dates_year_apply(text_dates_ctx *ctx, size_t pos, text_dates_year_pick *pick) {
    uint32_t value = 0u;
    size_t year_end = 0u;
    text_dates_year_status status = text_dates_parse_year(ctx, pos, &value, &year_end);
    if (status == TEXT_DATES_YEAR_BAD) {
        return false;
    }
    if (status == TEXT_DATES_YEAR_OK) {
        pick->end = year_end;
        pick->year = value;
        pick->has_year = 1u;
    }
    return true;
}

bool text_dates_month_year(text_dates_ctx *ctx, size_t day_end, text_dates_year_pick *pick) {
    pick->end = day_end;
    pick->year = 0u;
    pick->has_year = 0u;
    size_t cursor = text_dates_skip_space(ctx, day_end);
    if (cursor < ctx->text.len && text_dates_byte(ctx, cursor) == ',') {
        size_t after = text_dates_skip_space(ctx, cursor + 1u);
        return text_dates_year_apply(ctx, after, pick);
    }
    if (cursor == day_end) return true;
    return text_dates_year_apply(ctx, cursor, pick);
}

bool text_dates_word_year(text_dates_ctx *ctx, size_t month_end, text_dates_year_pick *pick) {
    pick->end = month_end;
    pick->year = 0u;
    pick->has_year = 0u;
    size_t cursor = text_dates_skip_space(ctx, month_end);
    if (cursor == month_end) return true;
    return text_dates_year_apply(ctx, cursor, pick);
}
