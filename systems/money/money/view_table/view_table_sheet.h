#ifndef SYSTEMS_MONEY_MONEY_VIEW_TABLE_VIEW_TABLE_SHEET_H
#define SYSTEMS_MONEY_MONEY_VIEW_TABLE_VIEW_TABLE_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_month/costs_month.h"

enum {
    VIEW_TABLE_SHEET_NIGHT_MIN = 10957,
    VIEW_TABLE_SHEET_NIGHT_MAX = 47481,
    VIEW_TABLE_COLUMNS_MAX = 5,
    VIEW_TABLE_NIGHTS_PAGE_MAX = 12,
    VIEW_TABLE_BILLS_PAGE_MAX = 8,
    VIEW_TABLE_HEAD_ID_BYTES = 28
};

enum {
    VIEW_TABLE_PART_NIGHTS = 1,
    VIEW_TABLE_PART_HEAD = 2,
    VIEW_TABLE_PART_BILLS = 3,
    VIEW_TABLE_PART_SUGS = 4
};

typedef struct view_table_scratch {
    costs_month_scratch month_work;
    int64_t line_cents[COSTS_LINES_CAP];
    uint32_t line_missing[COSTS_LINES_CAP];
    uint32_t line_gap[COSTS_LINES_CAP];
    uint8_t line_seen[COSTS_LINES_CAP];
    uint8_t line_overflow[COSTS_LINES_CAP];
    uint32_t columns[VIEW_TABLE_COLUMNS_MAX];
    int32_t nights[COSTS_MONTH_NIGHTS_CAP];
    uint32_t total_lines;
    uint32_t column_count;
    uint32_t left_out_count;
    uint32_t night_count;
    uint32_t gap_night_count;
    uint32_t more_miss;
    uint32_t more_bills;
} view_table_scratch;

typedef struct view_table_sheet_read {
    const costs_month_input *input;
    const costs_month *month;
    const costs_gaps *gaps;
    view_table_scratch *scratch;
    core_str_t after;
    uint32_t part;
    uint32_t limit;
} view_table_sheet_read;

typedef struct view_table_columns {
    const uint32_t *line;
    const costs_gaps *gaps;
    uint32_t count;
    int32_t first;
} view_table_columns;

extern const ev_module view_table_module;
extern const rows_table view_table_nights_table;
extern const rows_table view_table_head_table;
extern const rows_table view_table_bills_table;
extern const rows_table view_table_sugs_table;

__attribute__((warn_unused_result)) const char *view_table_unit(const costs_book *book, uint32_t line);
__attribute__((warn_unused_result)) const char *view_table_sheet_unit(const costs_book *book, const costs_gaps *gaps, uint32_t line);
__attribute__((warn_unused_result)) bool view_table_sheet_head_id(const costs_book *book, const view_table_columns *columns,
                                                                  char out[VIEW_TABLE_HEAD_ID_BYTES]);
__attribute__((warn_unused_result)) bool view_table_sheet_plan(const view_table_sheet_read *read);
__attribute__((warn_unused_result)) uint32_t view_table_sheet_before(const view_table_sheet_read *read, core_str_t after);
__attribute__((warn_unused_result)) bool view_table_sheet_collect(const view_table_sheet_read *read, unsigned char *place, uint32_t capacity,
                                                                  uint32_t *bytes);

#endif
