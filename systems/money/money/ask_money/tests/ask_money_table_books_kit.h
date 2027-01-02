#ifndef SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_TABLE_BOOKS_KIT_H
#define SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_TABLE_BOOKS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/money/money/ask_money/ask_money_sheet.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_month/costs_month.h"
#include "systems/money/money/view_table/view_table_sheet.h"

enum {
    TABLE_JUNE = 20605,
    TABLE_TONIGHT = 20637,
    TABLE_EVENING_S = 36000,
    TABLE_LENGTH_S = 10800,
    TABLE_JSON_BYTES = 131072,
    TABLE_ARENA_BYTES = 524288,
    TABLE_REQ_BYTES = 8192,
    TABLE_DRAIN_STEPS = 20,
    TABLE_OFFSET_S = 7200,
    TABLE_CENTS_EUR = 100
};

typedef struct table_views {
    const json_value_t *head;
    const json_value_t *nights;
    const json_value_t *bills;
    const json_value_t *sugs;
} table_views;

extern costs_book table_book;
extern money_venue_venue table_venue;
extern money_sales_shared_sales table_sales;
extern costs_month table_month;
extern costs_gaps table_gaps;
extern ask_money_sheet_table_plan table_cols;

__attribute__((warn_unused_result)) uint64_t table_rand(uint64_t *state);
void table_build_month(uint64_t seed);
void table_reckon(void);
__attribute__((warn_unused_result)) bool table_col_of(uint32_t line, uint32_t *col_out);
__attribute__((warn_unused_result)) bool table_gather_views(core_arena_t *arena, table_views *views);
__attribute__((warn_unused_result)) bool table_check_gap_visible(const table_views *views, const costs_gap *gap, core_arena_t *arena);
__attribute__((warn_unused_result)) bool table_check_head_and_nights(const table_views *views);
__attribute__((warn_unused_result)) bool table_is_multi_event(uint32_t line, int32_t day);
__attribute__((warn_unused_result)) bool table_only_multi_event_left(void);

#endif
