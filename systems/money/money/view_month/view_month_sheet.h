#ifndef SYSTEMS_MONEY_MONEY_VIEW_MONTH_VIEW_MONTH_SHEET_H
#define SYSTEMS_MONEY_MONEY_VIEW_MONTH_VIEW_MONTH_SHEET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/costs_month/costs_month.h"

enum { VIEW_MONTH_SHEET_NIGHT_MIN = 10957, VIEW_MONTH_SHEET_NIGHT_MAX = 47481 };

enum { VIEW_MONTH_CARD_COSTS = 1, VIEW_MONTH_CARD_APART = 2, VIEW_MONTH_CARD_NIGHTS = 3 };

typedef struct view_month_sheet_read {
    const costs_book *book;
    const money_venue_venue *venue;
    const costs_month *month;
    int32_t first;
    uint8_t reserved[4];
} view_month_sheet_read;

extern const ev_module view_month_module;
extern const rows_table view_month_sheet_table;

__attribute__((warn_unused_result)) size_t view_month_sheet_words(int32_t first, char *place, size_t capacity);
__attribute__((warn_unused_result)) bool view_month_sheet_has(const costs_month *month, uint32_t card);
__attribute__((warn_unused_result)) bool view_month_sheet_collect(const view_month_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes);

#endif
