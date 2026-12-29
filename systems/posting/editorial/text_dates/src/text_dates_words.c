#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

static size_t text_dates_row_add(text_dates_ctx *ctx, size_t pos, text_dates_row *row) {
    uint32_t day = 0u;
    const size_t end = text_dates_parse_day_token(ctx, pos, &day);
    if (end == 0u) return 0u;
    const uint32_t slot = row->count;
    row->count += 1u;
    if (slot < TEXT_DATES_ROW_MOST) {
        row->start[slot] = pos;
        row->token_end[slot] = end;
        row->days[slot] = day;
    }
    if (text_dates_byte(ctx, end) != '.' || text_dates_is_digit(text_dates_byte(ctx, end + 1u))) return end;
    row->has_dot = 1u;
    return end + 1u;
}

bool text_dates_word_follows(text_dates_ctx *ctx, size_t pos) {
    const size_t after = text_dates_skip_space(ctx, pos);
    text_dates_month month;
    return after > pos && text_dates_month_at(ctx, after, &month);
}

bool text_dates_date_follows(text_dates_ctx *ctx, size_t pos) {
    if (text_dates_numeric_follows(ctx, pos)) return true;
    uint32_t day = 0u;
    const size_t end = text_dates_parse_day_token(ctx, pos, &day);
    return end != 0u && text_dates_word_follows(ctx, end);
}

static bool text_dates_row_month(text_dates_ctx *ctx, const text_dates_row *row, size_t after, text_dates_month *month) {
    if (text_dates_month_at(ctx, after, month)) {
        if (row->has_dot != 0u && month->is_german == 0u) return false;
        return !text_dates_may_is_verb(ctx, row->start[0], month);
    }
    size_t of_end = 0u;
    if (row->has_dot != 0u || !text_dates_match_word(ctx, after, "of", &of_end)) return false;
    const size_t next = text_dates_skip_space(ctx, of_end);
    return next > of_end && text_dates_month_at(ctx, next, month);
}

static size_t text_dates_between_days(text_dates_ctx *ctx, size_t pos) {
    static const char *const words[] = {"and", "to", "und", "bis", "\xD0\xB8", "\xD0\xB4\xD0\xBE"};
    const uint8_t byte = text_dates_byte(ctx, pos);
    if (byte == '&') return pos + 1u;
    const size_t joint = byte == '/' ? 0u : text_dates_joint(ctx, pos);
    if (joint != 0u) return joint;
    for (size_t idx = 0u; idx < sizeof words / sizeof words[0]; idx++) {
        size_t word_end = 0u;
        if (text_dates_match_word(ctx, pos, words[idx], &word_end)) return word_end;
    }
    return 0u;
}

static size_t text_dates_row_sep(text_dates_ctx *ctx, size_t pos, text_dates_row *row) {
    if (row->has_slash != 0u) return 0u;
    const uint8_t byte = text_dates_byte(ctx, pos);
    if (byte == ',') return pos + 1u;
    if (byte != '/' || row->count != 1u) return text_dates_between_days(ctx, pos);
    row->has_slash = 1u;
    return pos + 1u;
}

static bool text_dates_row_rises(const text_dates_row *row) {
    return row->has_slash == 0u || row->days[0] < row->days[1];
}

static text_dates_piece text_dates_make_piece(uint32_t day, uint32_t month, const text_dates_year_pick *pick) {
    text_dates_piece piece = {
        .day = day,
        .month = month,
        .year = pick->year,
        .has_year = pick->has_year,
    };
    return piece;
}

static bool text_dates_pick_right_ok(text_dates_ctx *ctx, const text_dates_year_pick *pick) {
    if (pick->has_year != 0u) return text_dates_year_right_ok(ctx, pick->end);
    return text_dates_right_ok(ctx, pick->end);
}

static size_t text_dates_row_overflow(text_dates_ctx *ctx, const text_dates_row *row, size_t cursor) {
    const size_t after = text_dates_skip_space(ctx, cursor);
    text_dates_month month;
    if (after == cursor || !text_dates_row_month(ctx, row, after, &month)) return 0u;
    text_dates_year_pick pick;
    if (!text_dates_word_year(ctx, month.end, &pick)) return 0u;
    if (text_dates_pick_right_ok(ctx, &pick) && !text_dates_refused_after(ctx, pick.end)) ctx->out->is_cut = 1u;
    return pick.end;
}

static void text_dates_emit_row(text_dates_ctx *ctx, const text_dates_row *row, uint32_t month, const text_dates_year_pick *pick) {
    for (uint32_t idx = 0u; idx < row->count; idx++) {
        const text_dates_piece piece = text_dates_make_piece(row->days[idx], month, pick);
        const size_t end = (idx + 1u == row->count) ? pick->end : row->token_end[idx];
        text_dates_emit(ctx, text_dates_piece_day(ctx, &piece), row->start[idx], end);
    }
}

static size_t text_dates_finish_row(text_dates_ctx *ctx, const text_dates_row *row, const text_dates_month *month) {
    text_dates_year_pick pick;
    if (!text_dates_row_rises(row)) return 0u;
    if (!text_dates_word_year(ctx, month->end, &pick)) return 0u;
    if (!text_dates_pick_right_ok(ctx, &pick)) return 0u;
    if (!text_dates_refused_after(ctx, pick.end)) text_dates_emit_row(ctx, row, month->month, &pick);
    return pick.end;
}

static size_t text_dates_word_row_step(text_dates_ctx *ctx, text_dates_row *row, size_t cursor, bool *finished) {
    const size_t after = text_dates_skip_space(ctx, cursor);
    text_dates_month month;
    *finished = after > cursor && text_dates_row_month(ctx, row, after, &month);
    if (*finished) return text_dates_finish_row(ctx, row, &month);
    const size_t sep_end = text_dates_row_sep(ctx, after, row);
    if (sep_end == 0u) return 0u;
    return text_dates_row_add(ctx, text_dates_skip_space(ctx, sep_end), row);
}

size_t text_dates_word_row(text_dates_ctx *ctx, size_t pos) {
    if (!text_dates_left_ok(ctx, pos)) return 0u;
    text_dates_row row = {0};
    size_t cursor = text_dates_row_add(ctx, pos, &row);
    if (cursor == 0u) return 0u;
    while (row.count <= TEXT_DATES_ROW_MOST) {
        bool finished = false;
        cursor = text_dates_word_row_step(ctx, &row, cursor, &finished);
        if (cursor == 0u || finished) return cursor;
    }
    return text_dates_row_overflow(ctx, &row, cursor);
}

static bool text_dates_is_said_of(uint32_t point) {
    if (point == '+' || point == '%' || point == '/' || text_dates_point_is_digit(point)) return true;
    return text_dates_is_letter_point(point) || text_dates_is_currency_point(point);
}

static bool text_dates_later_is_day(text_dates_ctx *ctx, size_t end) {
    const uint8_t mark = text_dates_byte(ctx, end);
    const size_t after = text_dates_skip_space(ctx, end);
    uint32_t point = 0u;
    size_t width = 0u;
    uint32_t year = 0u;
    size_t year_end = 0u;
    if ((mark == '.' || mark == ':') && text_dates_is_digit(text_dates_byte(ctx, end + 1u))) return false;
    if (after > end && text_dates_parse_year(ctx, after, &year, &year_end) == TEXT_DATES_YEAR_OK) return true;
    const size_t joined = text_dates_joint(ctx, after);
    if (joined != 0u && text_dates_is_digit(text_dates_byte(ctx, text_dates_skip_space(ctx, joined)))) return false;
    return !text_dates_decode(ctx, after, &point, &width) || !text_dates_is_said_of(point);
}

static size_t text_dates_later_day(text_dates_ctx *ctx, const text_dates_row *row, size_t cursor, text_dates_token *later) {
    const size_t sep_end = text_dates_between_days(ctx, text_dates_skip_space(ctx, cursor));
    if (sep_end == 0u) return 0u;
    later->start = text_dates_skip_space(ctx, sep_end);
    later->end = text_dates_parse_day_token(ctx, later->start, &later->day);
    if (later->end == 0u || later->day <= row->days[row->count - 1u]) return 0u;
    return text_dates_later_is_day(ctx, later->end) ? later->end : 0u;
}

static void text_dates_later_days(text_dates_ctx *ctx, text_dates_row *row, text_dates_year_pick *pick) {
    while (row->count < TEXT_DATES_ROW_MOST && pick->has_year == 0u) {
        text_dates_token later = {0};
        text_dates_year_pick next;
        if (text_dates_later_day(ctx, row, pick->end, &later) == 0u) return;
        if (!text_dates_month_year(ctx, later.end, &next)) return;
        row->start[row->count] = later.start;
        row->token_end[row->count] = later.end;
        row->days[row->count] = later.day;
        row->count += 1u;
        *pick = next;
    }
}

static bool text_dates_month_and_day(text_dates_ctx *ctx, size_t pos, text_dates_month *month, text_dates_row *row) {
    if (!text_dates_left_ok(ctx, pos) || !text_dates_month_at(ctx, pos, month)) return false;
    const size_t day_start = text_dates_skip_space(ctx, month->end);
    if (day_start == month->end) return false;
    row->count = 1u;
    row->start[0] = pos;
    row->token_end[0] = text_dates_parse_day_token(ctx, day_start, &row->days[0]);
    return row->token_end[0] != 0u;
}

size_t text_dates_month_first(text_dates_ctx *ctx, size_t pos) {
    text_dates_month month;
    text_dates_row row = {0};
    text_dates_year_pick pick;
    if (!text_dates_month_and_day(ctx, pos, &month, &row)) return 0u;
    if (!text_dates_month_year(ctx, row.token_end[0], &pick)) return 0u;
    const text_dates_piece piece = text_dates_make_piece(row.days[0], month.month, &pick);
    if (text_dates_piece_day(ctx, &piece) < 0 || !text_dates_pick_right_ok(ctx, &pick)) return 0u;
    if (text_dates_refused_after(ctx, pick.end)) return pick.end;
    text_dates_later_days(ctx, &row, &pick);
    text_dates_emit_row(ctx, &row, month.month, &pick);
    return pick.end;
}
