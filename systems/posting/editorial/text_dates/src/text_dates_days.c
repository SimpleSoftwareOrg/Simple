#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

enum {
    TEXT_DATES_DECIMAL = 10,
    TEXT_DATES_CENTURY = 2000,
    TEXT_DATES_TEEN_FIRST = 11,
    TEXT_DATES_ENGLISH_TEEN_LAST = 13,
    TEXT_DATES_BULGARIAN_TEEN_LAST = 19
};

typedef enum text_dates_ending {
    TEXT_DATES_ENDING_NONE = 0,
    TEXT_DATES_ENDING_FIRST = 1,
    TEXT_DATES_ENDING_SECOND = 2,
    TEXT_DATES_ENDING_THIRD = 3,
    TEXT_DATES_ENDING_SEVENTH = 4
} text_dates_ending;

typedef struct text_dates_ending_row {
    const char *text;
    text_dates_ending ending;
    uint8_t reserved[4];
} text_dates_ending_row;

static const text_dates_ending_row TEXT_DATES_ENGLISH_ENDINGS[] = {
    {.text = "st", .ending = TEXT_DATES_ENDING_FIRST},
    {.text = "nd", .ending = TEXT_DATES_ENDING_SECOND},
    {.text = "rd", .ending = TEXT_DATES_ENDING_THIRD},
    {.text = "th", .ending = TEXT_DATES_ENDING_SEVENTH},
    {.text = NULL}
};

static const text_dates_ending_row TEXT_DATES_BULGARIAN_ENDINGS[] = {
    {.text = "\xD0\xB2\xD0\xB8", .ending = TEXT_DATES_ENDING_FIRST},
    {.text = "\xD1\x80\xD0\xB8", .ending = TEXT_DATES_ENDING_SECOND},
    {.text = "\xD1\x82\xD0\xB8", .ending = TEXT_DATES_ENDING_THIRD},
    {.text = "\xD0\xBC\xD0\xB8", .ending = TEXT_DATES_ENDING_SEVENTH},
    {.text = NULL}
};

static const text_dates_ending TEXT_DATES_ENGLISH_BY_DIGIT[TEXT_DATES_DECIMAL] = {
    TEXT_DATES_ENDING_SEVENTH, TEXT_DATES_ENDING_FIRST, TEXT_DATES_ENDING_SECOND, TEXT_DATES_ENDING_THIRD, TEXT_DATES_ENDING_SEVENTH,
    TEXT_DATES_ENDING_SEVENTH, TEXT_DATES_ENDING_SEVENTH, TEXT_DATES_ENDING_SEVENTH, TEXT_DATES_ENDING_SEVENTH, TEXT_DATES_ENDING_SEVENTH
};

static const text_dates_ending TEXT_DATES_BULGARIAN_BY_DIGIT[TEXT_DATES_DECIMAL] = {
    TEXT_DATES_ENDING_THIRD, TEXT_DATES_ENDING_FIRST, TEXT_DATES_ENDING_SECOND, TEXT_DATES_ENDING_THIRD, TEXT_DATES_ENDING_THIRD,
    TEXT_DATES_ENDING_THIRD, TEXT_DATES_ENDING_THIRD, TEXT_DATES_ENDING_SEVENTH, TEXT_DATES_ENDING_SEVENTH, TEXT_DATES_ENDING_THIRD
};

text_dates_scan text_dates_read_digits(text_dates_ctx *ctx, size_t pos, uint32_t limit) {
    text_dates_scan scan = {.end = pos};
    while (scan.count < limit) {
        uint8_t byte = text_dates_byte(ctx, scan.end);
        if (!text_dates_is_digit(byte)) {
            break;
        }
        uint32_t digit = (uint32_t)byte - '0';
        scan.value = scan.value * TEXT_DATES_DECIMAL + digit;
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

static bool text_dates_english_ending_ok(uint32_t day, text_dates_ending ending) {
    if (day >= TEXT_DATES_TEEN_FIRST && day <= TEXT_DATES_ENGLISH_TEEN_LAST) return ending == TEXT_DATES_ENDING_SEVENTH;
    return ending == TEXT_DATES_ENGLISH_BY_DIGIT[day % TEXT_DATES_DECIMAL];
}

static bool text_dates_bulgarian_ending_ok(uint32_t day, text_dates_ending ending) {
    if (day >= TEXT_DATES_TEEN_FIRST && day <= TEXT_DATES_BULGARIAN_TEEN_LAST) return ending == TEXT_DATES_ENDING_THIRD;
    const text_dates_ending right = TEXT_DATES_BULGARIAN_BY_DIGIT[day % TEXT_DATES_DECIMAL];
    return ending == right || (right == TEXT_DATES_ENDING_SEVENTH && ending == TEXT_DATES_ENDING_THIRD);
}

static text_dates_ending text_dates_read_ending(text_dates_ctx *ctx, size_t pos, const text_dates_ending_row *row, size_t *end) {
    while (row->text != NULL && !text_dates_match_word(ctx, pos, row->text, end)) row += 1;
    return row->ending;
}

static size_t text_dates_day_ordinal(text_dates_ctx *ctx, size_t token_end, uint32_t day_value) {
    uint8_t next = text_dates_byte(ctx, token_end);
    size_t ending_end = 0u;
    if (text_dates_is_ascii_alpha(next)) {
        text_dates_ending ending = text_dates_read_ending(ctx, token_end, TEXT_DATES_ENGLISH_ENDINGS, &ending_end);
        if (ending == TEXT_DATES_ENDING_NONE) return token_end;
        return text_dates_english_ending_ok(day_value, ending) ? ending_end : 0u;
    }
    if (next == '-' || text_dates_is_cyrillic_lead(next)) {
        size_t start = next == '-' ? token_end + 1u : token_end;
        text_dates_ending ending = text_dates_read_ending(ctx, start, TEXT_DATES_BULGARIAN_ENDINGS, &ending_end);
        if (ending == TEXT_DATES_ENDING_NONE) return token_end;
        return text_dates_bulgarian_ending_ok(day_value, ending) ? ending_end : 0u;
    }
    return token_end;
}

size_t text_dates_parse_day_token(text_dates_ctx *ctx, size_t pos, uint32_t *day) {
    text_dates_scan scan = text_dates_read_digits(ctx, pos, TEXT_DATES_DAY_DIGITS);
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
    if (scan->count == TEXT_DATES_SHORT_YEAR_DIGITS) {
        *year = TEXT_DATES_CENTURY + scan->value;
        return true;
    }
    if (scan->count != TEXT_DATES_YEAR_DIGITS) return false;
    if (scan->value < (uint32_t)TEXT_DATES_YEAR_MIN || scan->value > (uint32_t)TEXT_DATES_YEAR_MAX) {
        return false;
    }
    *year = scan->value;
    return true;
}

static text_dates_year_status text_dates_year_digits(const text_dates_scan *scan, uint32_t *year) {
    if (scan->count != TEXT_DATES_YEAR_DIGITS) return TEXT_DATES_YEAR_NONE;
    if (!text_dates_year_accept(scan, year)) return TEXT_DATES_YEAR_BAD;
    return TEXT_DATES_YEAR_OK;
}

text_dates_year_status text_dates_parse_year(text_dates_ctx *ctx, size_t pos, uint32_t *year, size_t *end) {
    if (!text_dates_is_digit(text_dates_byte(ctx, pos))) return TEXT_DATES_YEAR_NONE;
    text_dates_scan scan = text_dates_read_digits(ctx, pos, TEXT_DATES_YEAR_DIGITS);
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
