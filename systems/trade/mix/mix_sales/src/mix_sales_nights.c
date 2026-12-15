#include "systems/trade/mix/mix_sales/src/mix_sales_part.h"

#include <string.h>

static uint32_t slot_of(int32_t night) {
    uint32_t bits;
    memcpy(&bits, &night, sizeof bits);
    return bits % MIX_SALES_NIGHTS;
}

static void bump(uint32_t *count, int64_t sign) {
    if (sign > 0 && *count < UINT32_MAX) (*count)++;
    if (sign < 0 && *count > 0) (*count)--;
}

static mix_sales_night *night_for(mix_sales_book *book, int32_t night) {
    mix_sales_night *found = &book->nights[slot_of(night)];
    if (found->night != night) {
        memset(found, 0, sizeof *found);
        found->night = night;
    }
    return found;
}

const mix_sales_night *mix_sales_night_of(const mix_sales_book *book, int32_t night) {
    const mix_sales_night *found;
    if (book == NULL || night == 0) return NULL;
    found = &book->nights[slot_of(night)];
    return found->night == night ? found : NULL;
}

uint8_t mix_sales_category_slot(const mix_sales_book *book, uint32_t item) {
    const mix_sales_item *found = mix_sales_item_at(book, item);
    if (found == NULL || found->groups[0] == 0) return MIX_SALES_NO_CATEGORY;
    for (uint8_t index = 0; index < book->category_count && index < MIX_SALES_CATEGORIES; index++) {
        if (book->categories[index].group == found->groups[0]) return index;
    }
    return MIX_SALES_NO_CATEGORY;
}

static void add_sum(mix_sales_sum *sum, const mix_sales_line *line, int64_t sign) {
    sum->cents += sign * line->line_cents;
    sum->quantity_milli += sign * line->quantity_milli;
}

static bool unknown(const mix_sales_book *book, uint32_t item) {
    const mix_sales_item *found = mix_sales_item_at(book, item);
    return found == NULL || found->pos_id == 0;
}

void mix_sales_night_add(mix_sales_book *book, const mix_sales_row *row, const mix_sales_line *line, int64_t sign) {
    mix_sales_night *night = night_for(book, row->night);
    if (!mix_sales_line_counts(line)) return;
    if ((line->flags & MIX_LINE_TIP) != 0) {
        night->tip_cents += sign * line->line_cents;
        return;
    }
    if (line->category < MIX_SALES_CATEGORIES) add_sum(&night->categories[line->category], line, sign);
    else add_sum(&night->uncategorised, line, sign);
    if (unknown(book, line->item)) bump(&night->unknown_lines, sign);
    if (row->reg == MIX_REG_DOOR && line->line_cents == 0) bump(&night->comps, sign);
}

void mix_sales_night_count(mix_sales_book *book, int32_t night, int64_t sign) {
    bump(&night_for(book, night)->receipts, sign);
}
