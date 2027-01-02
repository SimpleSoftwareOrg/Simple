#ifndef SYSTEMS_MONEY_MONEY_VIEW_GAPS_VIEW_GAPS_SHEET_H
#define SYSTEMS_MONEY_MONEY_VIEW_GAPS_VIEW_GAPS_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_month/costs_month.h"

enum { VIEW_GAPS_SHEET_NIGHT_MIN = 10957, VIEW_GAPS_SHEET_NIGHT_MAX = 47481 };

enum { VIEW_GAPS_PART_QUESTIONS = 1, VIEW_GAPS_PART_SUM = 2, VIEW_GAPS_OPEN_DAYS_MAX = 3 };

typedef struct view_gaps_open {
    int32_t day[VIEW_GAPS_OPEN_DAYS_MAX];
    uint32_t count;
} view_gaps_open;

typedef struct view_gaps_sheet_read {
    const costs_book *book;
    const money_venue_venue *venue;
    const costs_month *month;
    const costs_gaps *gaps;
    const view_gaps_open *open;
    core_str_t after;
    int32_t first;
    uint32_t part;
    uint32_t limit;
    uint32_t reserved;
} view_gaps_sheet_read;

extern const ev_module view_gaps_module;
extern const rows_table view_gaps_sheet_table;

__attribute__((warn_unused_result)) bool view_gaps_sheet_has(const costs_gaps *gaps, uint32_t part);
__attribute__((warn_unused_result)) uint32_t view_gaps_sheet_before(const costs_gaps *gaps, core_str_t after);
__attribute__((warn_unused_result)) bool view_gaps_sheet_collect(const view_gaps_sheet_read *read, unsigned char *place, uint32_t capacity,
                                                                 uint32_t *bytes);

#endif
