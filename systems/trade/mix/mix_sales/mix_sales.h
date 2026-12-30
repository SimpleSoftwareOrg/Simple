#ifndef SYSTEMS_TRADE_MIX_SALES_MIX_SALES_H
#define SYSTEMS_TRADE_MIX_SALES_MIX_SALES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/trade/mix/catalog/mix_catalog.h"

enum {
    MIX_SALES_ITEMS = 512,
    MIX_SALES_CATEGORIES = 64,
    MIX_SALES_GROUPS = 4,
    MIX_SALES_ROWS = 65536,
    MIX_SALES_INDEX = 131072,
    MIX_SALES_LINES = 131072,
    MIX_SALES_NAME_BYTES = 56,
    MIX_SALES_NIGHTS = 1024,
    MIX_SALES_NO_CATEGORY = 255,
    MIX_SALES_UTC_OFFSET_S = 7200
};

enum { MIX_KEPT_VOID = 2 };

enum { MIX_ROW_LINES = 1, MIX_ROW_MONEY = 2, MIX_ROW_MORE = 4, MIX_ROW_TOTAL = 8, MIX_ROW_TURNED = 16 };

typedef struct mix_sales_item {
    char inventory[MIX_INVENTORY_BYTES];
    char name[MIX_SALES_NAME_BYTES];
    uint32_t pos_id;
    int32_t price_cents;
    uint32_t groups[MIX_SALES_GROUPS];
} mix_sales_item;

typedef struct mix_sales_category {
    uint32_t group;
    char name[MIX_SALES_NAME_BYTES];
} mix_sales_category;

typedef struct mix_sales_row {
    uint32_t receipt;
    int32_t night;
    int64_t complete_utc;
    int64_t money_us;
    int32_t total_cents;
    int32_t cash_cents;
    int32_t card_cents;
    int32_t other_cents;
    int32_t tip_cents;
    uint32_t line_first;
    uint8_t line_count;
    uint8_t reg;
    uint8_t status;
    uint8_t kind;
    uint8_t flags;
    uint8_t money_status;
    uint8_t hour;
    uint8_t reserved;
} mix_sales_row;

typedef struct mix_sales_line {
    uint32_t item;
    int32_t quantity_milli;
    int32_t unit_cents;
    int32_t line_cents;
    uint8_t hour;
    uint8_t flags;
    uint8_t category;
    uint8_t reserved;
} mix_sales_line;

typedef struct mix_sales_sum {
    int64_t cents;
    int64_t quantity_milli;
} mix_sales_sum;

typedef struct mix_sales_amounts {
    int64_t lines_cents;
    int64_t tip_cents;
    int64_t total_cents;
    int64_t discount_cents;
    int64_t above_cents;
} mix_sales_amounts;

typedef struct mix_sales_night {
    int32_t night;
    uint32_t receipts;
    uint32_t unknown_lines;
    uint32_t comps;
    int64_t tip_cents;
    mix_sales_sum uncategorised;
    mix_sales_sum categories[MIX_SALES_CATEGORIES];
} mix_sales_night;

typedef struct mix_sales_book {
    mix_sales_item items[MIX_SALES_ITEMS];
    mix_sales_category categories[MIX_SALES_CATEGORIES];
    mix_sales_row rows[MIX_SALES_ROWS];
    uint32_t index[MIX_SALES_INDEX];
    mix_sales_line lines[MIX_SALES_LINES];
    mix_sales_night nights[MIX_SALES_NIGHTS];
    uint32_t item_count;
    uint32_t category_count;
    uint32_t row_next;
    uint32_t row_count;
    uint32_t lines_written;
    uint32_t menu_full;
    uint32_t parts_dropped;
    uint32_t evicted;
    uint32_t unsubtracted;
    uint32_t reserved;
} mix_sales_book;

typedef struct mix_sales_state {
    mix_sales_book book;
} mix_sales_state;

_Static_assert(sizeof(mix_sales_item) == 100, "a menu item is 100 bytes");
_Static_assert(sizeof(mix_sales_row) == 56, "a receipt row is 56 bytes");
_Static_assert(sizeof(mix_sales_line) == 20, "a line is 20 bytes");
_Static_assert(sizeof(mix_sales_night) == 1064, "a night is 1,064 bytes");

extern const ev_module mix_sales_module;

__attribute__((warn_unused_result)) const mix_sales_row *mix_sales_row_of(const mix_sales_book *book, uint32_t receipt);
__attribute__((warn_unused_result)) const mix_sales_line *mix_sales_line_at(const mix_sales_book *book, uint32_t absolute);
__attribute__((warn_unused_result)) bool mix_sales_line_counts(const mix_sales_line *line);
__attribute__((warn_unused_result)) bool mix_sales_only_paid(const mix_sales_row *row);
__attribute__((warn_unused_result)) bool mix_sales_amounts_of(const mix_sales_book *book, const mix_sales_row *row, mix_sales_amounts *amounts);
__attribute__((warn_unused_result)) const mix_sales_item *mix_sales_item_at(const mix_sales_book *book, uint32_t item);
__attribute__((warn_unused_result)) const mix_sales_night *mix_sales_night_of(const mix_sales_book *book, int32_t night);

#endif
