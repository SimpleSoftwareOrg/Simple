#ifndef SYSTEMS_TRADE_MIX_SOLD_MIX_SOLD_H
#define SYSTEMS_TRADE_MIX_SOLD_MIX_SOLD_H

#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"

enum { MIX_SOLD_NIGHTS = 64, MIX_SOLD_QUIET_S = 60, MIX_SOLD_RETRY_S = 60 };

typedef struct mix_sold_night {
    int32_t night;
    uint8_t pending;
    uint8_t final_sent;
    uint8_t reserved[2];
    int64_t sent_s;
} mix_sold_night;

typedef struct mix_sold_book {
    mix_sold_night nights[MIX_SOLD_NIGHTS];
    uint32_t wake_s;
    uint32_t dropped;
    uint32_t sent;
    uint32_t capped;
} mix_sold_book;

typedef struct mix_sold_state {
    mix_sold_book book;
} mix_sold_state;

typedef struct mix_sold_sum {
    int64_t cents;
    int32_t quantity_milli;
    uint32_t reserved;
} mix_sold_sum;

typedef struct mix_sold_scratch {
    mix_sold_book after;
    mix_sold_sum sums[MIX_SALES_ITEMS + 1];
} mix_sold_scratch;

_Static_assert(sizeof(mix_sold_night) == 16, "a sold night is 16 bytes");

extern const ev_module mix_sold_module;
extern const clockwake_probe mix_sold_clock_probe;

__attribute__((warn_unused_result)) const mix_sold_night *mix_sold_night_of(const mix_sold_book *book, int32_t night);
__attribute__((warn_unused_result)) int64_t mix_sold_due_s(const mix_sold_night *slot);
__attribute__((warn_unused_result)) clockwake_need mix_sold_need(const mix_sold_book *book, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need mix_sold_need_view(const ev_view *view, int64_t time_us);

#endif
