#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

static bool text_dates_numeric_year_value(text_dates_ctx *ctx, size_t after, uint32_t *year, size_t *end) {
    text_dates_scan scan = text_dates_read_digits(ctx, after, TEXT_DATES_YEAR_DIGITS);
    if (scan.count != TEXT_DATES_SHORT_YEAR_DIGITS && scan.count != TEXT_DATES_YEAR_DIGITS) {
        return false;
    }
    if (text_dates_is_digit(text_dates_byte(ctx, scan.end))) {
        return false;
    }
    uint32_t value = 0u;
    if (!text_dates_year_accept(&scan, &value)) {
        return false;
    }
    if (text_dates_byte(ctx, scan.end) == '.' && text_dates_is_digit(text_dates_byte(ctx, scan.end + 1u))) {
        return false;
    }
    *year = value;
    *end = scan.end;
    return true;
}

static bool text_dates_numeric_year(text_dates_ctx *ctx, text_dates_piece *piece, uint8_t sep, size_t *end) {
    if (text_dates_byte(ctx, *end) != sep) {
        return true;
    }
    size_t after = *end + 1u;
    if (!text_dates_is_digit(text_dates_byte(ctx, after))) {
        if (sep == '.') *end = after;
        return true;
    }
    uint32_t year = 0u;
    size_t year_end = 0u;
    if (!text_dates_numeric_year_value(ctx, after, &year, &year_end)) {
        return false;
    }
    piece->year = year;
    piece->has_year = 1u;
    piece->is_short_year = year_end - after == TEXT_DATES_SHORT_YEAR_DIGITS ? 1u : 0u;
    *end = year_end;
    return true;
}

static bool text_dates_numeric_core(text_dates_ctx *ctx, size_t pos, text_dates_piece *piece, size_t *end) {
    text_dates_scan day = text_dates_read_digits(ctx, pos, TEXT_DATES_DAY_DIGITS);
    if (!text_dates_num_ok(ctx, &day, 1u, TEXT_DATES_DAY_MAX)) return false;
    uint8_t sep = text_dates_byte(ctx, day.end);
    if (sep != '.' && sep != '/') return false;
    text_dates_scan month = text_dates_read_digits(ctx, day.end + 1u, TEXT_DATES_MONTH_DIGITS);
    if (!text_dates_num_ok(ctx, &month, 1u, TEXT_DATES_MONTH_MAX)) {
        return false;
    }
    piece->day = day.value;
    piece->month = month.value;
    piece->year = 0u;
    piece->has_year = 0u;
    piece->is_short_year = 0u;
    piece->is_short_month = month.count == 1u ? 1u : 0u;
    piece->has_slash = sep == '/' ? 1u : 0u;
    *end = month.end;
    if (!text_dates_numeric_year(ctx, piece, sep, end)) return false;
    return sep == '.' || piece->has_year != 0u || month.count == TEXT_DATES_MONTH_DIGITS;
}

static bool text_dates_numeric_right_ok(text_dates_ctx *ctx, const text_dates_piece *piece, size_t end) {
    if (piece->has_year != 0u) return text_dates_year_right_ok(ctx, end);
    return text_dates_right_ok(ctx, end);
}

static bool text_dates_numeric_is_amount(text_dates_ctx *ctx, const text_dates_piece *piece, size_t end) {
    if (text_dates_refused_after(ctx, end)) return true;
    if (piece->has_year != 0u || piece->day > TEXT_DATES_HOUR_MAX) return false;
    return text_dates_byte(ctx, end - 1u) != '.' && text_dates_clock_half_after(ctx, end);
}

static bool text_dates_numeric_refused(text_dates_ctx *ctx, const text_dates_piece *piece, size_t end) {
    text_dates_piece next = {0};
    size_t next_end = 0u;
    if (text_dates_numeric_is_amount(ctx, piece, end)) return true;
    const size_t joined = text_dates_joint(ctx, end);
    return joined != 0u && text_dates_numeric_core(ctx, joined, &next, &next_end) && text_dates_numeric_is_amount(ctx, &next, next_end);
}

static bool text_dates_is_marks(const text_dates_piece *piece) {
    return piece->has_slash != 0u && piece->has_year == 0u && piece->month == TEXT_DATES_MARKS_OUT_OF && piece->day <= TEXT_DATES_MARKS_OUT_OF;
}

static bool text_dates_pair_is_number(const text_dates_pair *pair) {
    return pair->has_slash != 0u && (pair->piece.has_slash != 0u || pair->piece.is_short_year != 0u);
}

bool text_dates_numeric_follows(text_dates_ctx *ctx, size_t pos) {
    text_dates_piece piece = {0};
    size_t end = 0u;
    return text_dates_numeric_core(ctx, pos, &piece, &end) && !text_dates_numeric_refused(ctx, &piece, end);
}

static bool text_dates_pair_second(text_dates_ctx *ctx, text_dates_pair *pair) {
    if (!text_dates_numeric_core(ctx, pair->second, &pair->piece, &pair->end)) return false;
    if (pair->has_dot == 0u && pair->piece.has_year == 0u && pair->piece.is_short_month != 0u) return false;
    return text_dates_numeric_right_ok(ctx, &pair->piece, pair->end);
}

static void text_dates_pair_emit(text_dates_ctx *ctx, const text_dates_pair *pair) {
    if (text_dates_pair_is_number(pair) || text_dates_numeric_refused(ctx, &pair->piece, pair->end)) return;
    if (pair->first.day < pair->piece.day) {
        text_dates_piece earlier = pair->piece;
        earlier.day = pair->first.day;
        text_dates_emit(ctx, text_dates_piece_day(ctx, &earlier), pair->first.start, pair->first.end);
    }
    text_dates_emit(ctx, text_dates_piece_day(ctx, &pair->piece), pair->second, pair->end);
}

size_t text_dates_try_pair(text_dates_ctx *ctx, size_t pos) {
    if (!text_dates_left_ok(ctx, pos)) return 0u;
    text_dates_pair pair = {.first = {.start = pos}};
    pair.first.end = text_dates_parse_day_token(ctx, pos, &pair.first.day);
    if (pair.first.end == 0u) return 0u;
    pair.has_dot = text_dates_byte(ctx, pair.first.end) == '.' ? 1u : 0u;
    pair.has_slash = text_dates_byte(ctx, pair.first.end + pair.has_dot) == '/' ? 1u : 0u;
    pair.second = text_dates_joint(ctx, pair.first.end + pair.has_dot);
    if (pair.second == 0u || !text_dates_pair_second(ctx, &pair)) return 0u;
    if (!text_dates_behind_phone(ctx, pos)) text_dates_pair_emit(ctx, &pair);
    return pair.end;
}

static bool text_dates_slash_is_days(text_dates_ctx *ctx, const text_dates_piece *piece, size_t end) {
    if (piece->has_slash == 0u || piece->has_year != 0u || piece->day >= piece->month) return false;
    return text_dates_word_follows(ctx, end);
}

size_t text_dates_try_numeric(text_dates_ctx *ctx, size_t pos) {
    if (!text_dates_left_ok(ctx, pos)) return 0u;
    text_dates_piece piece = {0};
    size_t end = 0u;
    if (!text_dates_numeric_core(ctx, pos, &piece, &end)) return 0u;
    if (!text_dates_numeric_right_ok(ctx, &piece, end)) return 0u;
    if (text_dates_slash_is_days(ctx, &piece, end)) return 0u;
    if (text_dates_is_marks(&piece) || text_dates_behind_phone(ctx, pos)) return end;
    if (!text_dates_numeric_refused(ctx, &piece, end)) text_dates_emit(ctx, text_dates_piece_day(ctx, &piece), pos, end);
    return end;
}
