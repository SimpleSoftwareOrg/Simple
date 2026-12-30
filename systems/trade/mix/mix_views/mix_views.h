#ifndef SYSTEMS_TRADE_MIX_MIX_VIEWS_MIX_VIEWS_H
#define SYSTEMS_TRADE_MIX_MIX_VIEWS_MIX_VIEWS_H

#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"

enum {
    MIX_VIEWS_ARENA_BYTES = 131072,
    MIX_VIEWS_TEXT_BYTES = 1024,
    MIX_VIEWS_NIGHTS_MAX = 62,
    MIX_VIEWS_OFFSET_MAX = 16384,
    MIX_VIEWS_TEXT_STOP = 24000,
    MIX_VIEWS_HOURS = 24,
    MIX_VIEWS_RATES = 101,
    MIX_VIEWS_TILLS = MIX_REG_OTHER + 1,
    MIX_VIEWS_GROUPS = MIX_SALES_CATEGORIES + 1
};

typedef struct mix_views_sum {
    int64_t cents;
    int64_t quantity_milli;
} mix_views_sum;

typedef struct mix_views_totals {
    mix_views_sum items[MIX_SALES_ITEMS + 1];
    mix_views_sum groups[MIX_VIEWS_GROUPS];
    mix_views_sum hours[MIX_VIEWS_HOURS][MIX_VIEWS_GROUPS];
    mix_views_sum unknown;
    mix_views_sum comps;
    int64_t tips_cents;
    int64_t income_cents;
    int64_t bar_cents;
    int64_t discount_cents;
    int64_t above_cents;
    int64_t paired_total_cents;
    int64_t paired_money_cents;
    uint32_t receipts;
    uint32_t discounts;
    uint32_t discount_tills[MIX_VIEWS_TILLS];
    uint32_t discount_rates[MIX_VIEWS_RATES];
    uint32_t lines_gone;
    uint32_t paid_only;
    uint32_t lines_more;
} mix_views_totals;

typedef struct mix_views_scratch {
    _Alignas(16) unsigned char arena[MIX_VIEWS_ARENA_BYTES];
    char text[MIX_VIEWS_TEXT_BYTES];
    char args[CALL_ARGS_MAX];
    mix_views_totals totals;
    uint32_t order[MIX_SALES_ROWS];
} mix_views_scratch;

extern const ev_module mix_views_module;

#endif
