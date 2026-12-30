#include "lib/view/words/words.h"
#include "systems/trade/mix/mix_views/src/mix_views_part.h"

enum { MONEY_NAMES = 4, PAGE_LIMIT = ROWS_TEXT_MAX - 1 };

static const char *const register_names[] = {"", "door", "bar", "other"};
static const char *const status_names[] = {"", "", ", deleted", ", still open", ", temporary", ", other status"};

static const char *const money_names[] = {"", ", still open", "", ", voided"};

static void put_header(rows *builder, const mix_views_run *run) {
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "Receipts of the ");
    mix_views_put_range(builder, &run->query);
    if (run->query.reg != 0u) {
        rows_literal(builder, ", ");
        rows_literal(builder, register_names[run->query.reg]);
    }
    if (run->query.hour_given != 0u) {
        rows_literal(builder, ", hour ");
        rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, run->query.hour);
    }
    rows_literal(builder, ": ");
    rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, run->count);
    rows_literal(builder, run->count == 1u ? " receipt\n" : " receipts\n");
}

static void put_part(rows *builder, const char *label, int32_t cents, bool *first) {
    if (cents == 0) return;
    rows_literal(builder, *first ? " (" : ", ");
    rows_literal(builder, label);
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, cents);
    *first = false;
}

static void put_payment(rows *builder, const mix_sales_row *row) {
    bool first = true;
    if ((row->flags & MIX_ROW_MONEY) == 0u) {
        rows_literal(builder, " (payment not known yet)");
        return;
    }
    put_part(builder, "cash ", row->cash_cents, &first);
    put_part(builder, "card ", row->card_cents, &first);
    put_part(builder, "other ", row->other_cents, &first);
    if (!first) rows_literal(builder, ")");
    if (row->tip_cents != 0) {
        rows_literal(builder, ", tip ");
        words_put_euro(builder, MIX_VIEWS_KEY_CENTS, row->tip_cents);
    }
}

static void put_head(rows *builder, const mix_sales_row *row) {
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    if (row->complete_utc == 0) rows_literal(builder, "--:--");
    else words_put_clock(builder, MIX_VIEWS_KEY_DAY, row->complete_utc, MIX_SALES_UTC_OFFSET_S);
    rows_literal(builder, " ");
    rows_literal(builder, register_names[row->reg <= MIX_REG_OTHER ? row->reg : 0u]);
    rows_literal(builder, " receipt ");
    rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, row->receipt);
    if ((row->flags & MIX_ROW_TOTAL) != 0u) {
        rows_literal(builder, ": ");
        words_put_euro(builder, MIX_VIEWS_KEY_CENTS, row->total_cents);
    }
    put_payment(builder, row);
    if (row->kind == MIX_KIND_REFUND) rows_literal(builder, ", refund");
    rows_literal(builder, status_names[row->status <= MIX_STATUS_OTHER ? row->status : 0u]);
    if ((row->flags & MIX_ROW_LINES) == 0u) rows_literal(builder, money_names[row->money_status < MONEY_NAMES ? row->money_status : 0u]);
    rows_literal(builder, "\n");
}

static void put_line(rows *builder, const mix_sales_book *book, const mix_sales_line *line) {
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "  ");
    mix_views_put_quantity(builder, line->quantity_milli);
    rows_literal(builder, " x ");
    mix_views_put_item(builder, book, line->item);
    rows_literal(builder, (line->flags & MIX_LINE_TIP) != 0u ? " (tip) at " : " (");
    if ((line->flags & MIX_LINE_TIP) == 0u) {
        mix_views_put_group(builder, book, line->category);
        rows_literal(builder, ") at ");
    }
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, line->unit_cents);
    rows_literal(builder, " = ");
    words_put_euro(builder, MIX_VIEWS_KEY_CENTS, line->line_cents);
    rows_literal(builder, mix_sales_line_counts(line) ? "\n" : ", deleted\n");
}

static void put_no_lines(rows *builder, const mix_sales_row *row) {
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    if (mix_sales_only_paid(row)) {
        rows_literal(builder, "  (payment only: its lines were never read; backfill_sales_lines reads a past night)\n");
    } else {
        rows_literal(builder, "  (known from Money only: no lines were read)\n");
    }
}

static void put_more(rows *builder, const mix_sales_row *row) {
    if ((row->flags & MIX_ROW_MORE) == 0u) return;
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "  (more lines than these ");
    rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, row->line_count);
    rows_literal(builder, ": the rest was not read)\n");
}

static void put_lines(rows *builder, const mix_sales_book *book, const mix_sales_row *row) {
    if ((row->flags & MIX_ROW_LINES) == 0u) {
        put_no_lines(builder, row);
        return;
    }
    for (uint32_t index = 0; index < row->line_count; index++) {
        const mix_sales_line *line = mix_sales_line_at(book, row->line_first + index);
        if (line == NULL) {
            rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
            rows_literal(builder, "  (lines no longer kept)\n");
            return;
        }
        put_line(builder, book, line);
    }
    put_more(builder, row);
}

static void put_continue(rows *builder, uint64_t place) {
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "More: continue with offset ");
    rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, place);
    rows_literal(builder, ".\n");
}

static void put_not_shown(rows *builder, uint32_t count) {
    rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
    rows_literal(builder, "  (");
    rows_unsigned(builder, MIX_VIEWS_KEY_COUNT, count);
    rows_literal(builder, count == 1u ? " line not shown)\n" : " lines not shown)\n");
}

static bool fits_within(uint32_t shown, uint32_t limit, uint32_t first, uint32_t second) {
    return shown <= limit && first <= limit - shown && second <= limit - shown - first;
}

static uint32_t probe_done(const rows *probe) {
    return probe->overflow ? UINT32_MAX : rows_shown(probe);
}

static uint32_t measure_continue(uint64_t place) {
    rows probe = {.capacity = UINT32_MAX, .counting = true};
    put_continue(&probe, place);
    return probe_done(&probe);
}

static uint32_t measure_not_shown(uint32_t count) {
    rows probe = {.capacity = UINT32_MAX, .counting = true};
    put_not_shown(&probe, count);
    return probe_done(&probe);
}

static uint32_t measure_more(const mix_sales_row *row) {
    rows probe = {.capacity = UINT32_MAX, .counting = true};
    put_more(&probe, row);
    return probe_done(&probe);
}

static uint32_t measure_line(const mix_sales_book *book, const mix_sales_line *line) {
    rows probe = {.capacity = UINT32_MAX, .counting = true};
    put_line(&probe, book, line);
    return probe_done(&probe);
}

static uint32_t measure_receipt(const mix_sales_book *book, const mix_sales_row *row) {
    rows probe = {.capacity = UINT32_MAX, .counting = true};
    put_head(&probe, row);
    put_lines(&probe, book, row);
    return probe_done(&probe);
}

static void put_lines_fitting(rows *builder, const mix_sales_book *book, const mix_sales_row *row, uint32_t budget) {
    uint32_t more;
    if ((row->flags & MIX_ROW_LINES) == 0u) {
        put_no_lines(builder, row);
        return;
    }
    more = measure_more(row);
    for (uint32_t index = 0; index < row->line_count; index++) {
        const mix_sales_line *line = mix_sales_line_at(book, row->line_first + index);
        uint32_t left = row->line_count - index;
        uint32_t line_len;
        uint32_t tail;
        uint32_t reserve;
        if (line == NULL) {
            rows_begin(builder, MIX_VIEWS_SHAPE_LINE);
            rows_literal(builder, "  (lines no longer kept)\n");
            return;
        }
        line_len = measure_line(book, line);
        tail = left > 1u ? measure_not_shown(left - 1u) : 0u;
        reserve = tail > UINT32_MAX - more ? UINT32_MAX : tail + more;
        if (!fits_within(rows_shown(builder), budget, line_len, reserve)) {
            put_not_shown(builder, left);
            put_more(builder, row);
            return;
        }
        put_line(builder, book, line);
    }
    put_more(builder, row);
}

void mix_views_fill_receipts(rows *builder, const void *subject) {
    const mix_views_run *run = subject;
    put_header(builder, run);
    for (uint64_t place = run->query.offset; place < run->count; place++) {
        const mix_sales_row *row = &run->book->rows[run->scratch->order[place]];
        uint32_t after_more = place + 1u < run->count ? measure_continue(place + 1u) : 0u;
        uint32_t need = measure_receipt(run->book, row);
        if (place > run->query.offset && (rows_shown(builder) > MIX_VIEWS_TEXT_STOP ||
                                          !fits_within(rows_shown(builder), PAGE_LIMIT, need, after_more))) {
            put_continue(builder, place);
            return;
        }
        if (fits_within(rows_shown(builder), PAGE_LIMIT, need, after_more)) {
            put_head(builder, row);
            put_lines(builder, run->book, row);
            continue;
        }
        put_head(builder, row);
        put_lines_fitting(builder, run->book, row, after_more < PAGE_LIMIT ? PAGE_LIMIT - after_more : 0u);
    }
}
