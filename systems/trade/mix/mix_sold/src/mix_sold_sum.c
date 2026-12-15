#include <string.h>

#include "systems/trade/mix/mix_sold/src/mix_sold_part.h"

static bool counted(const mix_sales_row *row, int32_t night) {
    return row->receipt != 0 && row->night == night && (row->flags & MIX_ROW_LINES) != 0 && row->status == MIX_STATUS_NORMAL;
}

static int32_t saturated(int32_t sum, int32_t add) {
    if (add > 0 && sum > INT32_MAX - add) return INT32_MAX;
    if (add < 0 && sum < INT32_MIN - add) return INT32_MIN;
    return sum + add;
}

static void add_line(mix_sold_sum *sums, const mix_sales_line *line) {
    if (!mix_sales_line_counts(line) || (line->flags & MIX_LINE_TIP) != 0) return;
    if (line->item == 0 || line->item > MIX_SALES_ITEMS) return;
    sums[line->item].cents += line->line_cents;
    sums[line->item].quantity_milli = saturated(sums[line->item].quantity_milli, line->quantity_milli);
}

static void sum_night(const mix_sales_book *sales, int32_t night, mix_sold_sum *sums) {
    for (uint32_t place = 0; place < MIX_SALES_ROWS; place++) {
        const mix_sales_row *row = &sales->rows[place];
        if (!counted(row, night)) continue;
        for (uint32_t index = 0; index < row->line_count; index++) add_line(sums, mix_sales_line_at(sales, row->line_first + index));
    }
}

static bool kept(const mix_sales_book *sales, const mix_sold_sum *sums, uint32_t item) {
    const mix_sales_item *found = mix_sales_item_at(sales, item);
    if (found == NULL || found->pos_id == 0) return false;
    return sums[item].cents != 0 || sums[item].quantity_milli != 0;
}

static uint16_t count_kept(const mix_sales_book *sales, const mix_sold_sum *sums, bool *capped) {
    uint16_t count = 0;
    *capped = false;
    for (uint32_t item = 1; item <= MIX_SALES_ITEMS; item++) {
        if (!kept(sales, sums, item)) continue;
        if (count == MIX_SOLD_MAX) *capped = true;
        else count++;
    }
    return count;
}

static void write_records(unsigned char *into, const mix_sales_book *sales, const mix_sold_sum *sums, uint16_t count) {
    uint16_t written = 0;
    for (uint32_t item = 1; item <= MIX_SALES_ITEMS && written < count; item++) {
        mix_sold_product product;
        if (!kept(sales, sums, item)) continue;
        product = (mix_sold_product){.pos_id = mix_sales_item_at(sales, item)->pos_id,
                                     .quantity_milli = sums[item].quantity_milli, .cents = sums[item].cents};
        memcpy(into + written * sizeof product, &product, sizeof product);
        written++;
    }
}

bool mix_sold_emit(ev_out *out, const mix_sales_book *sales, const mix_sold_pick *pick, mix_sold_scratch *scratch) {
    bool capped = false;
    uint16_t count;
    mix_night_sold fixed;
    unsigned char *payload;
    memset(scratch->sums, 0, sizeof scratch->sums);
    if (sales != NULL) sum_night(sales, pick->night, scratch->sums);
    count = sales != NULL ? count_kept(sales, scratch->sums, &capped) : 0;
    fixed = (mix_night_sold){.night = pick->night, .count = count, .final = pick->final};
    payload = mix_sold_emit_night_sold(out, &fixed, count * sizeof(mix_sold_product));
    if (payload == NULL) return false;
    if (count > 0) write_records(payload, sales, scratch->sums, count);
    ev_commit(out);
    if (capped && scratch->after.capped < UINT32_MAX) scratch->after.capped++;
    return true;
}
