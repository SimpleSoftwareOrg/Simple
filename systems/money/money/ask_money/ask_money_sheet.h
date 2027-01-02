#ifndef SYSTEMS_MONEY_MONEY_ASK_MONEY_ASK_MONEY_SHEET_H
#define SYSTEMS_MONEY_MONEY_ASK_MONEY_ASK_MONEY_SHEET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/money/money/costs_rules/costs_rules.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    ASK_MONEY_SHEET_EVENT_BYTES = 16,
    ASK_MONEY_SHEET_COLUMNS_MAX = 5,
    ASK_MONEY_SHEET_SAVE_MAX = 24,
    ASK_MONEY_SHEET_HEAD_ID_BYTES = 28,
    ASK_MONEY_SHEET_NIGHTS_MAX = 31
};

typedef struct ask_money_sheet_read {
    const costs_book *book;
    const money_venue_venue *venue;
    const money_sales_shared_sales *sales;
    core_arena_t *arena;
    core_buf_t *text;
    core_str_t arguments;
    uint32_t person;
    int32_t today;
} ask_money_sheet_read;

typedef struct ask_money_sheet_cost {
    int64_t seen;
    int64_t amount_cents;
    char event[ASK_MONEY_SHEET_EVENT_BYTES];
} ask_money_sheet_cost;

typedef struct ask_money_sheet_gap {
    int64_t seen;
} ask_money_sheet_gap;

typedef struct ask_money_sheet_table_plan {
    const char *unit[ASK_MONEY_SHEET_COLUMNS_MAX];
    uint32_t line[ASK_MONEY_SHEET_COLUMNS_MAX];
    uint32_t missing_nights[ASK_MONEY_SHEET_COLUMNS_MAX];
    uint64_t missing_bills;
    uint32_t count;
    uint8_t live_events[ASK_MONEY_SHEET_NIGHTS_MAX];
    char head_id[ASK_MONEY_SHEET_HEAD_ID_BYTES];
} ask_money_sheet_table_plan;

typedef enum { ASK_MONEY_SHEET_STANDS = 0, ASK_MONEY_SHEET_REFUSED = 1, ASK_MONEY_SHEET_UNREADABLE = 2 } ask_money_sheet_rc;

__attribute__((warn_unused_result)) ask_money_sheet_rc ask_money_sheet_set_cost(const ask_money_sheet_read *read, ask_money_sheet_cost *cost);
__attribute__((warn_unused_result)) ask_money_sheet_rc ask_money_sheet_answer_gap(const ask_money_sheet_read *read, ask_money_sheet_gap *gap);
__attribute__((warn_unused_result)) ask_money_sheet_rc ask_money_sheet_fill_costs(const ask_money_sheet_read *read, ask_money_sheet_gap *filled);
__attribute__((warn_unused_result)) ask_money_sheet_rc ask_money_sheet_set_till_day(const ask_money_sheet_read *read, ask_money_sheet_gap *day);
__attribute__((warn_unused_result)) bool ask_money_sheet_table_columns(const ask_money_sheet_read *read, int32_t first,
                                                                       ask_money_sheet_table_plan *columns);
__attribute__((warn_unused_result)) bool ask_money_sheet_line_vat(const ask_money_sheet_read *read, uint32_t line, int32_t day,
                                                                  uint16_t *vat);

#endif
