#ifndef SYSTEMS_TRADE_MIX_MIX_VIEWS_MIX_VIEWS_SHEETS_H
#define SYSTEMS_TRADE_MIX_MIX_VIEWS_MIX_VIEWS_SHEETS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/trade/mix/mix_views/mix_views.h"

enum { MIX_VIEWS_SHEET_MOST = 40, MIX_VIEWS_SHEET_ORDER = MIX_SALES_ITEMS + 1 };

typedef struct mix_views_bar_scratch {
    mix_views_sum groups[MIX_VIEWS_GROUPS];
    mix_views_sum items[MIX_SALES_ITEMS + 1];
    uint32_t order[MIX_VIEWS_SHEET_ORDER];
    int64_t income_cents;
    int64_t discount_cents;
    int64_t above_cents;
    uint32_t receipts_with_lines;
    uint32_t reserved;
} mix_views_bar_scratch;

typedef struct mix_views_bar_read {
    const mix_sales_book *book;
    mix_views_bar_scratch *scratch;
    int64_t bar_cents;
    int32_t night;
    uint32_t groups_most;
    uint32_t products_most;
    bool open;
    bool money_unknown;
    uint8_t reserved[2];
} mix_views_bar_read;

extern const rows_table mix_views_bar_table;

__attribute__((warn_unused_result)) bool mix_views_bar_collect(const mix_views_bar_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes);

#endif
