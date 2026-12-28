#include <string.h>

#include "systems/trade/mix/mix_views/src/mix_views_part.h"
#include "systems/trade/mix/mix_views/src/mix_views_sheet_part.h"

int64_t mix_views_sheet_more(int64_t first, int64_t second) {
    int64_t sum = 0;
    if (!__builtin_add_overflow(first, second, &sum)) return sum;
    return second < 0 ? INT64_MIN : INT64_MAX;
}

int64_t mix_views_sheet_less(int64_t first, int64_t second) {
    int64_t difference = 0;
    if (!__builtin_sub_overflow(first, second, &difference)) return difference;
    return second < 0 ? INT64_MAX : INT64_MIN;
}

static void add(mix_views_sum *sum, const mix_sales_line *line) {
    sum->cents = mix_views_sheet_more(sum->cents, line->line_cents);
    sum->quantity_milli = mix_views_sheet_more(sum->quantity_milli, line->quantity_milli);
}

static uint32_t group_of(const mix_sales_book *book, const mix_sales_line *line) {
    uint32_t slot = line->category;
    if (slot >= MIX_SALES_CATEGORIES || slot >= book->category_count || book->categories[slot].name[0] == 0) {
        return MIX_SALES_CATEGORIES;
    }
    return slot;
}

static void take_line(const mix_views_bar_read *read, const mix_sales_line *line) {
    if (!mix_sales_line_counts(line) || (line->flags & MIX_LINE_TIP) != 0u) return;
    add(&read->scratch->groups[group_of(read->book, line)], line);
    add(&read->scratch->items[line->item <= MIX_SALES_ITEMS ? line->item : 0u], line);
}

static void take_row(const mix_views_bar_read *read, const mix_sales_row *row) {
    mix_views_bar_scratch *scratch = read->scratch;
    mix_sales_amounts amounts;
    if (!mix_sales_amounts_of(read->book, row, &amounts)) return;
    int64_t income = mix_views_sheet_less(amounts.total_cents, amounts.tip_cents);
    scratch->income_cents = mix_views_sheet_more(scratch->income_cents, income);
    scratch->discount_cents = mix_views_sheet_more(scratch->discount_cents, amounts.discount_cents);
    scratch->above_cents = mix_views_sheet_more(scratch->above_cents, amounts.above_cents);
    if (row->line_count > 0u) scratch->receipts_with_lines++;
    for (uint32_t index = 0; index < row->line_count; index++) {
        take_line(read, mix_sales_line_at(read->book, row->line_first + index));
    }
}

void mix_views_sheet_scan(const mix_views_bar_read *read) {
    memset(read->scratch, 0, sizeof *read->scratch);
    for (uint32_t place = 0; place < MIX_SALES_ROWS; place++) {
        const mix_sales_row *row = &read->book->rows[place];
        if (row->reg != MIX_REG_BAR || !mix_views_counted(row, read->night, read->night)) continue;
        take_row(read, row);
    }
}
