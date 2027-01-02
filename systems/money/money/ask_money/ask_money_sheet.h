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

enum { ASK_MONEY_SHEET_EVENT_BYTES = 16 };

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

typedef enum { ASK_MONEY_SHEET_STANDS = 0, ASK_MONEY_SHEET_REFUSED = 1, ASK_MONEY_SHEET_UNREADABLE = 2 } ask_money_sheet_rc;

__attribute__((warn_unused_result)) ask_money_sheet_rc ask_money_sheet_set_cost(const ask_money_sheet_read *read, ask_money_sheet_cost *cost);
__attribute__((warn_unused_result)) ask_money_sheet_rc ask_money_sheet_answer_gap(const ask_money_sheet_read *read, ask_money_sheet_gap *gap);
__attribute__((warn_unused_result)) ask_money_sheet_rc ask_money_sheet_fill_costs(const ask_money_sheet_read *read, ask_money_sheet_gap *filled);

#endif
