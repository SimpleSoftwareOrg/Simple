#ifndef SYSTEMS_TRADE_MIX_MIX_ATTEND_MIX_ATTEND_H
#define SYSTEMS_TRADE_MIX_MIX_ATTEND_MIX_ATTEND_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/mix/mix_free/mix_free.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/trade/mix/mix_scheme/mix_scheme.h"

enum {
    MIX_ATTEND_BOOK_BYTES = 48,
    MIX_ATTEND_ARENA_BYTES = 131072,
    MIX_ATTEND_TEXT_BYTES = 1024,
    MIX_ATTEND_NIGHTS_MAX = 62,
    MIX_ATTEND_PRICES = 64,
    MIX_ATTEND_TEXT_STOP = 24000
};

typedef struct mix_attend_book {
    int64_t set_us;
    uint32_t pos_ids[MIX_ENTRIES_MAX];
    uint32_t sets;
    uint8_t count;
    uint8_t reserved[3];
} mix_attend_book;

typedef struct mix_attend_state {
    mix_attend_book book;
} mix_attend_state;

typedef struct mix_attend_sums {
    int64_t tickets_milli;
    int64_t paid_milli;
    int64_t paid_most_milli;
    int64_t paid_cents;
    int64_t comps_milli;
    int64_t comps_most_milli;
    int64_t hand_free_milli;
    int64_t free_milli;
    int64_t income_cents;
    int64_t bar_cents;
    int64_t discount_cents;
    uint32_t receipts;
    uint32_t lines_gone;
    uint32_t paid_only;
    uint32_t reserved;
} mix_attend_sums;

typedef struct mix_attend_price {
    int64_t quantity_milli;
    int64_t cents;
    uint32_t item;
    int32_t unit_cents;
    mix_scheme_visitors visitors;
    uint32_t reserved;
} mix_attend_price;

typedef struct mix_attend_totals {
    mix_attend_sums nights[MIX_ATTEND_NIGHTS_MAX];
    mix_attend_sums all;
    mix_scheme_pick picks[MIX_ATTEND_NIGHTS_MAX];
    mix_attend_price prices[MIX_ATTEND_PRICES];
    uint32_t price_count;
    uint32_t prices_dropped;
    uint32_t entry_count;
    uint8_t entry[MIX_SALES_ITEMS + 1];
} mix_attend_totals;

typedef struct mix_attend_scratch {
    _Alignas(16) unsigned char arena[MIX_ATTEND_ARENA_BYTES];
    char text[MIX_ATTEND_TEXT_BYTES];
    char args[CALL_ARGS_MAX];
    char reason[MIX_FREE_REASON_MAX];
    uint16_t free_people;
    uint16_t free_before;
    uint8_t free_reason_bytes;
    uint8_t free_changed;
    uint8_t free_reason_given;
    uint8_t free_had_reason;
    mix_attend_totals totals;
} mix_attend_scratch;

_Static_assert(sizeof(mix_attend_book) == MIX_ATTEND_BOOK_BYTES, "the entries book is 48 bytes");
_Static_assert(offsetof(mix_attend_book, set_us) == 0, "set_us is at 0");
_Static_assert(offsetof(mix_attend_book, pos_ids) == 8, "pos_ids is at 8");
_Static_assert(offsetof(mix_attend_book, sets) == 40, "sets is at 40");
_Static_assert(offsetof(mix_attend_book, count) == 44, "count is at 44");

extern const ev_module mix_attend_module;

void mix_attend_mark_entries(const mix_sales_book *book, const mix_attend_book *entries, uint8_t marks[MIX_SALES_ITEMS + 1]);
__attribute__((warn_unused_result)) uint32_t mix_attend_marked(const uint8_t marks[MIX_SALES_ITEMS + 1]);

#endif
