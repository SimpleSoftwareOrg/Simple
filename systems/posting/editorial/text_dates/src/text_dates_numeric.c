#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

static bool text_dates_numeric_year_value(text_dates_ctx *ctx, size_t after, uint32_t *year, size_t *end) {
    text_dates_scan scan = text_dates_read_digits(ctx, after, 4u);
    if (scan.count != 2u && scan.count != 4u) {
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
    *end = year_end;
    return true;
}

static bool text_dates_numeric_core(text_dates_ctx *ctx, size_t pos, text_dates_piece *piece, size_t *end) {
    text_dates_scan day = text_dates_read_digits(ctx, pos, 2u);
    if (!text_dates_num_ok(ctx, &day, 1u, TEXT_DATES_DAY_MAX)) return false;
    uint8_t sep = text_dates_byte(ctx, day.end);
    if (sep != '.' && sep != '/') {
        return false;
    }
    text_dates_scan month = text_dates_read_digits(ctx, day.end + 1u, 2u);
    if (!text_dates_num_ok(ctx, &month, 1u, TEXT_DATES_MONTH_MAX)) {
        return false;
    }
    piece->day = day.value;
    piece->month = month.value;
    piece->year = 0u;
    piece->has_year = 0u;
    *end = month.end;
    if (!text_dates_numeric_year(ctx, piece, sep, end)) return false;
    return sep == '.' || piece->has_year != 0u || month.count == 2u;
}

static size_t text_dates_numeric_finish(text_dates_ctx *ctx, size_t pos, const text_dates_piece *piece, size_t end) {
    if (text_dates_refused_after(ctx, end)) {
        return end;
    }
    int32_t local = text_dates_piece_day(ctx, piece);
    if (local < 0) {
        return end;
    }
    text_dates_emit(ctx, local, pos, end);
    return end;
}

size_t text_dates_try_numeric(text_dates_ctx *ctx, size_t pos) {
    if (!text_dates_left_ok(ctx, pos)) {
        return 0u;
    }
    text_dates_piece piece = {0};
    size_t end = 0u;
    if (!text_dates_numeric_core(ctx, pos, &piece, &end)) {
        return 0u;
    }
    if (piece.has_year != 0u ? !text_dates_year_right_ok(ctx, end) : !text_dates_right_ok(ctx, end)) {
        return 0u;
    }
    return text_dates_numeric_finish(ctx, pos, &piece, end);
}
