#include <string.h>

#include "systems/trade/mix/mix_views/src/mix_views_part.h"

enum { PERCENT = 100, HALF_ROUND_FACTOR = 2 };

bool mix_views_counted(const mix_sales_row *row, int32_t first, int32_t last) {
    if (row->receipt == 0u || row->night < first || row->night > last) return false;
    return (row->flags & MIX_ROW_LINES) != 0u && row->status == MIX_STATUS_NORMAL;
}

static void add(mix_views_sum *sum, const mix_sales_line *line) {
    sum->cents += line->line_cents;
    sum->quantity_milli += line->quantity_milli;
}

static uint32_t group_of(const mix_sales_line *line) {
    return line->category < MIX_SALES_CATEGORIES ? line->category : MIX_SALES_CATEGORIES;
}

static bool unknown_item(const mix_sales_book *book, uint32_t item) {
    const mix_sales_item *found = mix_sales_item_at(book, item);
    return found == NULL || found->pos_id == 0u;
}

static void take_line(const mix_views_run *run, const mix_sales_row *row, const mix_sales_line *line) {
    mix_views_totals *totals = &run->scratch->totals;
    uint32_t group = group_of(line);
    if (!mix_sales_line_counts(line)) return;
    if ((line->flags & MIX_LINE_TIP) != 0u) {
        totals->tips_cents += line->line_cents;
        return;
    }
    if (run->query.category != 0u && group + 1u != run->query.category) return;
    if (line->item <= MIX_SALES_ITEMS) add(&totals->items[line->item], line);
    add(&totals->groups[group], line);
    if (line->hour < MIX_VIEWS_HOURS) add(&totals->hours[line->hour][group], line);
    if (unknown_item(run->book, line->item)) add(&totals->unknown, line);
    if (row->reg == MIX_REG_DOOR && line->line_cents == 0) add(&totals->comps, line);
}

static int64_t size_of(int64_t cents) {
    return cents < 0 ? -cents : cents;
}

static void take_pair(mix_views_totals *totals, const mix_sales_row *row, int64_t total_cents) {
    if (row->reg != MIX_REG_BAR || (row->flags & MIX_ROW_MONEY) == 0u) return;
    totals->paired_total_cents += total_cents;
    int64_t money = (int64_t)row->cash_cents + row->card_cents + row->other_cents;
    totals->paired_money_cents += row->kind == MIX_KIND_REFUND ? -size_of(money) : money;
}

static uint32_t rate_of(const mix_sales_amounts *amounts) {
    int64_t whole = size_of(amounts->lines_cents - amounts->tip_cents);
    int64_t off = size_of(amounts->discount_cents) * PERCENT;
    uint32_t rate = 0;
    while (rate < MIX_VIEWS_RATES - 1u && (off - whole * rate) * HALF_ROUND_FACTOR >= whole) rate++;
    return rate;
}

static void take_discount(mix_views_totals *totals, const mix_sales_row *row, const mix_sales_amounts *amounts) {
    if (amounts->discount_cents == 0) return;
    totals->discount_cents += amounts->discount_cents;
    totals->discounts++;
    totals->discount_tills[row->reg < MIX_VIEWS_TILLS ? row->reg : 0u]++;
    totals->discount_rates[rate_of(amounts)]++;
}

static void take_amounts(mix_views_totals *totals, const mix_sales_row *row, const mix_sales_amounts *amounts) {
    int64_t income = amounts->total_cents - amounts->tip_cents;
    totals->income_cents += income;
    if (row->reg == MIX_REG_BAR) totals->bar_cents += income;
    take_discount(totals, row, amounts);
    totals->above_cents += amounts->above_cents;
    take_pair(totals, row, amounts->total_cents);
}

static void take_row(const mix_views_run *run, const mix_sales_row *row) {
    mix_views_totals *totals = &run->scratch->totals;
    mix_sales_amounts amounts;
    totals->receipts++;
    if (!mix_sales_amounts_of(run->book, row, &amounts)) {
        totals->lines_gone++;
        return;
    }
    if ((row->flags & MIX_ROW_MORE) != 0u) totals->lines_more++;
    take_amounts(totals, row, &amounts);
    for (uint32_t index = 0; index < row->line_count; index++) {
        take_line(run, row, mix_sales_line_at(run->book, row->line_first + index));
    }
}

static bool sells_more(const mix_views_totals *totals, uint32_t first, uint32_t second) {
    if (totals->items[first].cents != totals->items[second].cents) return totals->items[first].cents > totals->items[second].cents;
    return first < second;
}

void mix_views_sort_items(mix_views_run *run) {
    const mix_views_totals *totals = &run->scratch->totals;
    uint32_t *order = run->scratch->order;
    run->count = 0;
    for (uint32_t item = 0; item <= MIX_SALES_ITEMS; item++) {
        uint32_t place = run->count;
        if (totals->items[item].cents == 0 && totals->items[item].quantity_milli == 0) continue;
        for (; place > 0u && sells_more(totals, item, order[place - 1u]); place--) order[place] = order[place - 1u];
        order[place] = item;
        run->count++;
    }
}

void mix_views_scan(mix_views_run *run) {
    memset(&run->scratch->totals, 0, sizeof run->scratch->totals);
    for (uint32_t place = 0; place < MIX_SALES_ROWS; place++) {
        const mix_sales_row *row = &run->book->rows[place];
        if (mix_views_counted(row, run->query.first, run->query.last)) take_row(run, row);
        if (row->night >= run->query.first && row->night <= run->query.last && mix_sales_only_paid(row)) run->scratch->totals.paid_only++;
    }
    mix_views_sort_items(run);
}

static bool picked(const mix_views_query *query, const mix_sales_row *row) {
    if (row->receipt == 0u || row->night != query->first || (row->flags & (MIX_ROW_LINES | MIX_ROW_MONEY)) == 0u) return false;
    if (query->reg != 0u && row->reg != query->reg) return false;
    return query->hour_given == 0u || row->hour == query->hour;
}

static bool earlier(const mix_sales_book *book, uint32_t first, uint32_t second) {
    const mix_sales_row *one = &book->rows[first];
    const mix_sales_row *other = &book->rows[second];
    if (one->complete_utc != other->complete_utc) return one->complete_utc < other->complete_utc;
    return one->receipt < other->receipt;
}

void mix_views_pick_receipts(mix_views_run *run) {
    uint32_t *order = run->scratch->order;
    run->count = 0;
    for (uint32_t row = 0; row < MIX_SALES_ROWS; row++) {
        uint32_t place = run->count;
        if (!picked(&run->query, &run->book->rows[row])) continue;
        for (; place > 0u && earlier(run->book, row, order[place - 1u]); place--) order[place] = order[place - 1u];
        order[place] = row;
        run->count++;
    }
}
