#include <string.h>

#include "systems/trade/mix/mix_attend/src/mix_attend_part.h"

static bool asked(const mix_sales_row *row, const mix_attend_query *query) {
    if (row->receipt == 0u || row->night < query->first || row->night > query->last) return false;
    return query->hour_given == 0u || row->hour == query->hour;
}

static bool counted(const mix_sales_row *row) {
    return (row->flags & MIX_ROW_LINES) != 0u && row->status == MIX_STATUS_NORMAL;
}

static bool before(const mix_attend_price *price, const mix_sales_line *line) {
    if (price->item != line->item) return price->item < line->item;
    return price->unit_cents < line->unit_cents;
}

mix_attend_price *mix_attend_price_of(mix_attend_price *prices, uint32_t *count, uint32_t most, const mix_sales_line *line) {
    uint32_t place = 0;
    mix_attend_price *found = NULL;
    while (place < *count && before(&prices[place], line)) place++;
    if (place < *count && prices[place].item == line->item && prices[place].unit_cents == line->unit_cents) return &prices[place];
    if (*count >= most) return NULL;
    found = &prices[place];
    memmove(found + 1, found, (*count - place) * sizeof *found);
    *found = (mix_attend_price){.item = line->item, .unit_cents = line->unit_cents};
    (*count)++;
    return found;
}

static void add_visitors(const mix_scheme_visitors *each, int64_t quantity_milli, int64_t sums[2]) {
    sums[0] += quantity_milli * each->low;
    sums[1] += quantity_milli * each->high;
}

mix_scheme_visitors mix_attend_visitors(const mix_sales_book *book, const mix_scheme_entry *entry, const mix_sales_line *line) {
    const mix_sales_item *item = mix_sales_item_at(book, line->item);
    if (entry == NULL) return (mix_scheme_visitors){.low = 1, .high = 1};
    return mix_scheme_count(entry, item == NULL ? 0u : item->pos_id, line->unit_cents);
}

static mix_scheme_visitors visitors_of(const mix_attend_run *run, const mix_sales_row *row, const mix_sales_line *line) {
    return mix_attend_visitors(run->book, run->scratch->totals.picks[row->night - run->query.first].entry, line);
}

static void count_paid(mix_attend_sums *sums, const mix_sales_line *line, mix_scheme_visitors each) {
    int64_t visitors[2] = {0, 0};
    add_visitors(&each, line->quantity_milli, visitors);
    sums->tickets_milli += line->quantity_milli;
    sums->paid_milli += visitors[0];
    sums->paid_most_milli += visitors[1];
    sums->paid_cents += line->line_cents;
}

static void count_comp(mix_attend_sums *sums, const mix_sales_line *line, mix_scheme_visitors each) {
    int64_t visitors[2] = {0, 0};
    add_visitors(&each, line->quantity_milli, visitors);
    sums->comps_milli += visitors[0];
    sums->comps_most_milli += visitors[1];
}

void mix_attend_count_entry(mix_attend_sums *sums, uint8_t reg, const mix_sales_line *line, mix_scheme_visitors each) {
    if (line->line_cents != 0) count_paid(sums, line, each);
    else if (reg == MIX_REG_DOOR) count_comp(sums, line, each);
}

static void take_price(mix_attend_totals *totals, const mix_sales_line *line, mix_scheme_visitors each) {
    mix_attend_price *price = mix_attend_price_of(totals->prices, &totals->price_count, MIX_ATTEND_PRICES, line);
    if (price == NULL) {
        totals->prices_dropped++;
        return;
    }
    price->visitors = each;
    price->quantity_milli += line->quantity_milli;
    price->cents += line->line_cents;
}

static void take_line(const mix_attend_run *run, const mix_sales_row *row, const mix_sales_line *line) {
    mix_attend_totals *totals = &run->scratch->totals;
    mix_attend_sums *sums = &totals->nights[row->night - run->query.first];
    bool entry = line->item <= MIX_SALES_ITEMS && totals->entry[line->item] != 0u;
    if (!mix_sales_line_counts(line) || (line->flags & MIX_LINE_TIP) != 0u) return;
    if (entry && (line->line_cents != 0 || row->reg == MIX_REG_DOOR)) {
        mix_scheme_visitors each = visitors_of(run, row, line);
        mix_attend_count_entry(sums, row->reg, line, each);
        if (line->line_cents != 0) take_price(totals, line, each);
    } else if (line->line_cents == 0) {
        sums->free_milli += line->quantity_milli;
    }
}

static void take_amounts(mix_attend_sums *sums, const mix_sales_row *row, const mix_sales_amounts *amounts) {
    int64_t income = amounts->total_cents - amounts->tip_cents;
    sums->income_cents += income;
    if (row->reg == MIX_REG_BAR) sums->bar_cents += income;
    sums->discount_cents += amounts->discount_cents;
}

static void take_row(const mix_attend_run *run, const mix_sales_row *row) {
    mix_attend_sums *sums = &run->scratch->totals.nights[row->night - run->query.first];
    mix_sales_amounts amounts;
    sums->receipts++;
    if (!mix_sales_amounts_of(run->book, row, &amounts)) {
        sums->lines_gone++;
        return;
    }
    take_amounts(sums, row, &amounts);
    for (uint32_t index = 0; index < row->line_count; index++) {
        take_line(run, row, mix_sales_line_at(run->book, row->line_first + index));
    }
}

static void add_sums(mix_attend_sums *into, const mix_attend_sums *from) {
    into->tickets_milli += from->tickets_milli;
    into->paid_milli += from->paid_milli;
    into->paid_most_milli += from->paid_most_milli;
    into->paid_cents += from->paid_cents;
    into->comps_milli += from->comps_milli;
    into->comps_most_milli += from->comps_most_milli;
    into->hand_free_milli += from->hand_free_milli;
    into->free_milli += from->free_milli;
    into->income_cents += from->income_cents;
    into->bar_cents += from->bar_cents;
    into->discount_cents += from->discount_cents;
    into->receipts += from->receipts;
    into->lines_gone += from->lines_gone;
    into->paid_only += from->paid_only;
}

static void pick_schemes(const mix_attend_run *run) {
    for (int32_t night = run->query.first; night <= run->query.last; night++) {
        run->scratch->totals.picks[night - run->query.first] = mix_scheme_on(run->schemes, night);
    }
}

static void add_hand_free(const mix_attend_run *run) {
    if (run->query.hour_given != 0u) return;
    for (int32_t night = run->query.first; night <= run->query.last; night++) {
        uint16_t people = run->query.set_free != 0u ? run->scratch->free_people : mix_free_people_on(run->free_book, night);
        run->scratch->totals.nights[night - run->query.first].hand_free_milli = (int64_t)people * MIX_ATTEND_MILLI_PER_UNIT;
    }
}

void mix_attend_scan(mix_attend_run *run) {
    mix_attend_totals *totals = &run->scratch->totals;
    memset(totals, 0, sizeof *totals);
    mix_attend_mark(run);
    pick_schemes(run);
    for (uint32_t place = 0; place < MIX_SALES_ROWS; place++) {
        const mix_sales_row *row = &run->book->rows[place];
        if (!asked(row, &run->query)) continue;
        if (counted(row)) take_row(run, row);
        if (mix_sales_only_paid(row)) totals->nights[row->night - run->query.first].paid_only++;
    }
    add_hand_free(run);
    for (int32_t night = run->query.first; night <= run->query.last; night++) {
        add_sums(&totals->all, &totals->nights[night - run->query.first]);
    }
}
