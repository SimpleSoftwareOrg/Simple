#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

static size_t text_dates_row_first(text_dates_ctx *ctx, size_t pos, text_dates_row *row) {
    uint32_t day = 0u;
    size_t end = text_dates_parse_day_token(ctx, pos, &day);
    if (end == 0u) {
        return 0u;
    }
    row->start[0] = pos;
    row->token_end[0] = end;
    row->days[0] = day;
    row->count = 1u;
    return end;
}

static size_t text_dates_row_month_after(text_dates_ctx *ctx, size_t after, uint32_t *month, size_t *month_end) {
    if (text_dates_month_at(ctx, after, month, month_end)) {
        return *month_end;
    }
    size_t of_end = 0u;
    if (!text_dates_match_word(ctx, after, "of", &of_end)) {
        return 0u;
    }
    size_t next = text_dates_skip_space(ctx, of_end);
    if (next == of_end) {
        return 0u;
    }
    if (!text_dates_month_at(ctx, next, month, month_end)) {
        return 0u;
    }
    return *month_end;
}

static size_t text_dates_row_sep(text_dates_ctx *ctx, size_t pos) {
    if (pos >= ctx->text.len) return 0u;
    uint8_t byte = text_dates_byte(ctx, pos);
    if (byte == ',' || byte == '-') return pos + 1u;
    if (byte == 0xE2u) {
        uint8_t second = text_dates_byte(ctx, pos + 1u);
        uint8_t third = text_dates_byte(ctx, pos + 2u);
        if (second == 0x80u && (third == 0x93u || third == 0x94u)) return pos + 3u;
    }
    size_t word_end = 0u;
    if (text_dates_match_word(ctx, pos, "and", &word_end)) return word_end;
    if (text_dates_match_word(ctx, pos, "\xD0\xB8", &word_end)) return word_end;
    return 0u;
}

static size_t text_dates_row_next(text_dates_ctx *ctx, size_t sep_end, text_dates_row *row) {
    size_t next_start = text_dates_skip_space(ctx, sep_end);
    uint32_t next_day = 0u;
    size_t next_end = text_dates_parse_day_token(ctx, next_start, &next_day);
    if (next_end == 0u) {
        return 0u;
    }
    if (row->count >= TEXT_DATES_ROW_MOST) {
        row->count += 1u;
        return next_end;
    }
    uint32_t slot = row->count;
    row->start[slot] = next_start;
    row->token_end[slot] = next_end;
    row->days[slot] = next_day;
    row->count += 1u;
    return next_end;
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

static int32_t text_dates_row_local(text_dates_ctx *ctx, const text_dates_year_pick *pick, uint32_t month,
                                    uint32_t day) {
    text_dates_piece piece = text_dates_make_piece(day, month, pick);
    return text_dates_piece_day(ctx, &piece);
}

static bool text_dates_pick_right_ok(text_dates_ctx *ctx, const text_dates_year_pick *pick) {
    if (pick->has_year != 0u) return text_dates_year_right_ok(ctx, pick->end);
    return text_dates_right_ok(ctx, pick->end);
}

static size_t text_dates_row_overflow(text_dates_ctx *ctx, size_t cursor) {
    size_t after = text_dates_skip_space(ctx, cursor);
    if (after == cursor) {
        return 0u;
    }
    uint32_t month = 0u;
    size_t month_end = 0u;
    if (!text_dates_month_at(ctx, after, &month, &month_end)) {
        return 0u;
    }
    text_dates_year_pick pick;
    if (!text_dates_word_year(ctx, month_end, &pick)) {
        return 0u;
    }
    if (text_dates_pick_right_ok(ctx, &pick) && !text_dates_refused_after(ctx, pick.end)) ctx->out->is_cut = 1u;
    return pick.end;
}

static size_t text_dates_finish_row(text_dates_ctx *ctx, text_dates_row *row, uint32_t month, size_t month_end) {
    text_dates_year_pick pick;
    if (!text_dates_word_year(ctx, month_end, &pick)) return 0u;
    if (!text_dates_pick_right_ok(ctx, &pick)) return 0u;
    if (text_dates_refused_after(ctx, pick.end)) return pick.end;
    uint32_t idx = 0u;
    while (idx < row->count) {
        int32_t local = text_dates_row_local(ctx, &pick, month, row->days[idx]);
        if (local >= 0) {
            size_t end = (idx + 1u == row->count) ? pick.end : row->token_end[idx];
            text_dates_emit(ctx, local, row->start[idx], end);
        }
        idx += 1u;
    }
    return pick.end;
}

static size_t text_dates_word_row_step(text_dates_ctx *ctx, text_dates_row *row, size_t cursor, bool *finished) {
    *finished = false;
    size_t after = text_dates_skip_space(ctx, cursor);
    uint32_t month = 0u;
    size_t month_end = 0u;
    if (after > cursor) month_end = text_dates_row_month_after(ctx, after, &month, &month_end);
    if (month_end != 0u) {
        *finished = true;
        return text_dates_finish_row(ctx, row, month, month_end);
    }
    size_t sep_end = text_dates_row_sep(ctx, after);
    if (sep_end == 0u) return 0u;
    return text_dates_row_next(ctx, sep_end, row);
}

size_t text_dates_word_row(text_dates_ctx *ctx, size_t pos) {
    if (!text_dates_left_ok(ctx, pos)) return 0u;
    text_dates_row row = {0};
    size_t cursor = text_dates_row_first(ctx, pos, &row);
    if (cursor == 0u) return 0u;
    while (row.count <= TEXT_DATES_ROW_MOST) {
        bool finished = false;
        cursor = text_dates_word_row_step(ctx, &row, cursor, &finished);
        if (cursor == 0u) return 0u;
        if (finished) return cursor;
    }
    return text_dates_row_overflow(ctx, cursor);
}

static size_t text_dates_month_first_done(text_dates_ctx *ctx, size_t pos, const text_dates_piece *piece,
                                          const text_dates_year_pick *pick) {
    const size_t end = pick->end;
    int32_t local = text_dates_piece_day(ctx, piece);
    if (local < 0) {
        return 0u;
    }
    if (!text_dates_pick_right_ok(ctx, pick)) {
        return 0u;
    }
    if (text_dates_refused_after(ctx, end)) {
        return end;
    }
    text_dates_emit(ctx, local, pos, end);
    return end;
}

size_t text_dates_month_first(text_dates_ctx *ctx, size_t pos) {
    if (!text_dates_left_ok(ctx, pos)) return 0u;
    uint32_t month = 0u;
    size_t month_end = 0u;
    if (!text_dates_month_at(ctx, pos, &month, &month_end)) return 0u;
    size_t day_start = text_dates_skip_space(ctx, month_end);
    if (day_start == month_end) return 0u;
    uint32_t day = 0u;
    size_t day_end = text_dates_parse_day_token(ctx, day_start, &day);
    if (day_end == 0u) return 0u;
    text_dates_year_pick pick;
    if (!text_dates_month_year(ctx, day_end, &pick)) return 0u;
    text_dates_piece piece = text_dates_make_piece(day, month, &pick);
    return text_dates_month_first_done(ctx, pos, &piece, &pick);
}
