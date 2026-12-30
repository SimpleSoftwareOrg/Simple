#ifndef SYSTEMS_MONEY_MONEY_VIEW_COSTS_VIEW_COSTS_SHEET_H
#define SYSTEMS_MONEY_MONEY_VIEW_COSTS_VIEW_COSTS_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/costs_night/costs_night.h"

enum { VIEW_COSTS_SHEET_NIGHT_MIN = 10957, VIEW_COSTS_SHEET_NIGHT_MAX = 47481 };
enum { VIEW_COSTS_LINES_MOST = 15, VIEW_COSTS_BELOW_MOST = 3, VIEW_COSTS_GAPS_MOST = 8 };

typedef struct view_costs_choice {
    bool whole[COSTS_LINES_CAP];
    bool gap[COSTS_LINES_CAP];
} view_costs_choice;

typedef struct view_costs_scratch {
    costs_picked picked;
    costs_night_scratch gathered;
    costs_night reckoned;
    view_costs_choice choice;
} view_costs_scratch;

typedef struct view_costs_sheet_read {
    const costs_book *book;
    const money_venue_venue *venue;
    const money_sales_shared_sales *sales;
    view_costs_scratch *scratch;
    int32_t night;
    uint8_t reserved[4];
} view_costs_sheet_read;

extern const ev_module view_costs_module;
extern const rows_table view_costs_sheet_night_table;

__attribute__((warn_unused_result)) bool view_costs_sheet_known(const view_costs_sheet_read *read);
__attribute__((warn_unused_result)) bool view_costs_sheet_night_collect(const view_costs_sheet_read *read, unsigned char *place, uint32_t capacity,
                                                                        uint32_t *bytes);

#endif
