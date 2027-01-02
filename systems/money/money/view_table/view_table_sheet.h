#ifndef SYSTEMS_MONEY_MONEY_VIEW_TABLE_VIEW_TABLE_SHEET_H
#define SYSTEMS_MONEY_MONEY_VIEW_TABLE_VIEW_TABLE_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_month/costs_month.h"

enum {
    VIEW_TABLE_SHEET_NIGHT_MIN = 10957,
    VIEW_TABLE_SHEET_NIGHT_MAX = 47481,
    VIEW_TABLE_COLUMNS_MAX = 10
};

enum {
    VIEW_TABLE_PART_NIGHTS = 1,
    VIEW_TABLE_PART_HEAD = 2,
    VIEW_TABLE_PART_BILLS = 3
};

typedef struct view_table_scratch {
    costs_month_scratch month_work;
    int64_t line_cents[COSTS_LINES_CAP];
    uint32_t line_missing[COSTS_LINES_CAP];
    uint32_t line_gap[COSTS_LINES_CAP];
    uint8_t line_seen[COSTS_LINES_CAP];
    uint8_t line_overflow[COSTS_LINES_CAP];
    uint32_t columns[VIEW_TABLE_COLUMNS_MAX];
    uint32_t total_lines;
    uint32_t column_count;
    uint32_t left_out_count;
} view_table_scratch;

typedef struct view_table_sheet_read {
    const costs_month_input *input;
    const costs_month *month;
    const costs_gaps *gaps;
    view_table_scratch *scratch;
    uint32_t part;
    uint32_t reserved;
} view_table_sheet_read;

extern const ev_module view_table_module;
extern const rows_table view_table_sheet_table;

__attribute__((warn_unused_result)) bool view_table_sheet_collect(const view_table_sheet_read *read, unsigned char *place, uint32_t capacity,
                                                                  uint32_t *bytes);

#endif
