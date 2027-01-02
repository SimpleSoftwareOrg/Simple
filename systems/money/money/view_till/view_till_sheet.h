#ifndef SYSTEMS_MONEY_MONEY_VIEW_TILL_VIEW_TILL_SHEET_H
#define SYSTEMS_MONEY_MONEY_VIEW_TILL_VIEW_TILL_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/costs_month/costs_month.h"

enum {
    VIEW_TILL_SHEET_DAY_MIN = 10957,
    VIEW_TILL_SHEET_DAY_MAX = 47481,
    VIEW_TILL_PART_OPEN = 1,
    VIEW_TILL_PART_ALL = 2,
    VIEW_TILL_STATE_OPEN = 1,
    VIEW_TILL_STATE_TILL = 2,
    VIEW_TILL_DAYS_MAX = COSTS_MONTH_NIGHTS_CAP
};

typedef struct view_till_day {
    int64_t income_cents;
    uint32_t receipts;
    uint32_t voided;
    int32_t day;
    uint8_t state;
    bool income_known;
    uint8_t reserved[2];
} view_till_day;

typedef struct view_till_days {
    view_till_day rows[VIEW_TILL_DAYS_MAX];
    uint32_t count;
    uint32_t open_count;
} view_till_days;

typedef struct view_till_sheet_read {
    const view_till_days *days;
    int32_t first;
    uint32_t part;
} view_till_sheet_read;

extern const ev_module view_till_module;
extern const rows_table view_till_sheet_table;

void view_till_find(const costs_month_input *input, costs_month_scratch *scratch, view_till_days *out);
__attribute__((warn_unused_result)) bool view_till_sheet_has(const view_till_days *days, uint32_t part);
__attribute__((warn_unused_result)) bool view_till_sheet_collect(const view_till_sheet_read *read, unsigned char *place, uint32_t capacity,
                                                                 uint32_t *bytes);

#endif
