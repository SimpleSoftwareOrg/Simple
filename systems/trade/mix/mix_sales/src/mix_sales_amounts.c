#include "systems/trade/mix/mix_sales/src/mix_sales_part.h"

#include <string.h>

bool mix_sales_line_counts(const mix_sales_line *line) {
    return line != NULL && (line->flags & MIX_KEPT_VOID) == 0u;
}

static void take_line(mix_sales_amounts *amounts, const mix_sales_line *line) {
    if (!mix_sales_line_counts(line)) return;
    amounts->lines_cents += line->line_cents;
    if ((line->flags & MIX_LINE_TIP) != 0u) amounts->tip_cents += line->line_cents;
}

static void split_gap(mix_sales_amounts *amounts, bool refund) {
    int64_t gap = amounts->lines_cents - amounts->total_cents;
    bool discount = refund ? gap < 0 : gap > 0;
    if (discount) amounts->discount_cents = gap;
    else amounts->above_cents = -gap;
}

bool mix_sales_amounts_of(const mix_sales_book *book, const mix_sales_row *row, mix_sales_amounts *amounts) {
    memset(amounts, 0, sizeof *amounts);
    if (row == NULL) return false;
    for (uint32_t index = 0; index < row->line_count; index++) {
        const mix_sales_line *line = mix_sales_line_at(book, row->line_first + index);
        if (line == NULL) return false;
        take_line(amounts, line);
    }
    amounts->total_cents = (row->flags & MIX_ROW_TOTAL) != 0u ? row->total_cents : amounts->lines_cents;
    split_gap(amounts, row->kind == MIX_KIND_REFUND);
    return true;
}
