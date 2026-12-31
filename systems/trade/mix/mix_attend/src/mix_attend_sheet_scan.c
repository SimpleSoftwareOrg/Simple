#include <string.h>

#include "systems/trade/mix/mix_attend/src/mix_attend_part.h"
#include "systems/trade/mix/mix_attend/src/mix_attend_sheet_part.h"

int64_t mix_attend_sheet_more(int64_t first, int64_t second) {
    int64_t sum = 0;
    if (!__builtin_add_overflow(first, second, &sum)) return sum;
    return second < 0 ? INT64_MIN : INT64_MAX;
}

int64_t mix_attend_sheet_less(int64_t first, int64_t second) {
    int64_t difference = 0;
    if (!__builtin_sub_overflow(first, second, &difference)) return difference;
    return second < 0 ? INT64_MAX : INT64_MIN;
}

static void take_ticket(const mix_attend_door_read *read, const mix_sales_line *line) {
    mix_attend_door_scratch *scratch = read->scratch;
    mix_attend_door_sums *sums = &scratch->sums;
    mix_attend_price *price = mix_attend_price_of(scratch->prices, &scratch->price_count, MIX_ATTEND_SHEET_PRICES, line);
    if (price == NULL) {
        sums->rest_lines++;
        sums->rest_cents = mix_attend_sheet_more(sums->rest_cents, line->line_cents);
        sums->rest_milli = mix_attend_sheet_more(sums->rest_milli, line->quantity_milli);
        return;
    }
    price->cents = mix_attend_sheet_more(price->cents, line->line_cents);
    price->quantity_milli = mix_attend_sheet_more(price->quantity_milli, line->quantity_milli);
}

static bool an_entry(const mix_attend_door_read *read, const mix_sales_line *line) {
    return line->item <= MIX_SALES_ITEMS && read->scratch->entry[line->item] != 0u;
}

static void take_visitors(const mix_attend_door_read *read, const mix_sales_row *row, const mix_sales_line *line) {
    mix_attend_door_sums *sums = &read->scratch->sums;
    if (!an_entry(read, line) || (line->line_cents == 0 && row->reg != MIX_REG_DOOR)) return;
    sums->entry_lines++;
    mix_attend_count_entry(&sums->visitors, row->reg, line, mix_attend_visitors(read->book, read->scratch->pick.entry, line));
}

static void take_door_line(const mix_attend_door_read *read, const mix_sales_line *line) {
    mix_attend_door_sums *sums = &read->scratch->sums;
    if (!an_entry(read, line)) {
        sums->other_lines_cents = mix_attend_sheet_more(sums->other_lines_cents, line->line_cents);
    } else if (line->line_cents != 0) {
        take_ticket(read, line);
    }
}

static void take_sold_elsewhere(const mix_attend_door_read *read, const mix_sales_row *row, const mix_sales_line *line) {
    mix_attend_door_sums *sums = &read->scratch->sums;
    int64_t *cents = row->reg == MIX_REG_BAR ? &sums->bar_cents : &sums->till_cents;
    int64_t *milli = row->reg == MIX_REG_BAR ? &sums->bar_milli : &sums->till_milli;
    if (!an_entry(read, line) || line->line_cents == 0) return;
    *cents = mix_attend_sheet_more(*cents, line->line_cents);
    *milli = mix_attend_sheet_more(*milli, line->quantity_milli);
}

static void take_amounts(mix_attend_door_sums *sums, const mix_sales_row *row, const mix_sales_amounts *amounts) {
    int64_t income = mix_attend_sheet_less(amounts->total_cents, amounts->tip_cents);
    sums->income_cents = mix_attend_sheet_more(sums->income_cents, income);
    sums->discount_cents = mix_attend_sheet_more(sums->discount_cents, amounts->discount_cents);
    sums->above_cents = mix_attend_sheet_more(sums->above_cents, amounts->above_cents);
    if (row->line_count > 0u) sums->receipts_with_lines++;
}

static void take_line(const mix_attend_door_read *read, const mix_sales_row *row, const mix_sales_line *line) {
    if (!mix_sales_line_counts(line) || (line->flags & MIX_LINE_TIP) != 0u) return;
    take_visitors(read, row, line);
    if (row->reg == MIX_REG_DOOR) take_door_line(read, line);
    else take_sold_elsewhere(read, row, line);
}

static void take_row(const mix_attend_door_read *read, const mix_sales_row *row) {
    mix_sales_amounts amounts;
    if (!mix_sales_amounts_of(read->book, row, &amounts)) {
        read->scratch->sums.lines_gone++;
        return;
    }
    if (row->reg == MIX_REG_DOOR) take_amounts(&read->scratch->sums, row, &amounts);
    if (row->line_count > 0u) read->scratch->sums.night_receipts++;
    for (uint32_t index = 0; index < row->line_count; index++) {
        take_line(read, row, mix_sales_line_at(read->book, row->line_first + index));
    }
}

static bool counted(const mix_sales_row *row) {
    return (row->flags & MIX_ROW_LINES) != 0u && row->status == MIX_STATUS_NORMAL;
}

void mix_attend_sheet_scan(const mix_attend_door_read *read) {
    memset(read->scratch, 0, sizeof *read->scratch);
    mix_attend_mark_entries(read->book, read->entries, read->scratch->entry);
    read->scratch->pick = mix_scheme_on(read->schemes, read->night);
    for (uint32_t place = 0; place < MIX_SALES_ROWS; place++) {
        const mix_sales_row *row = &read->book->rows[place];
        if (row->receipt == 0u || row->night != read->night) continue;
        if (counted(row)) take_row(read, row);
        if (mix_sales_only_paid(row)) read->scratch->sums.paid_only++;
    }
    read->scratch->sums.visitors.hand_free_milli = (int64_t)mix_free_people_on(read->free_book, read->night) * MIX_ATTEND_MILLI_PER_UNIT;
}
