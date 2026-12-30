#ifndef SYSTEMS_MONEY_MONEY_VIEW_MONEY_VIEW_MONEY_NIGHT_SHEET_H
#define SYSTEMS_MONEY_MONEY_VIEW_MONEY_VIEW_MONEY_NIGHT_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum { VIEW_MONEY_SHEET_NIGHT_MIN = 10957, VIEW_MONEY_SHEET_NIGHT_MAX = 47481 };

typedef struct view_money_sheet_read {
    const money_sales_shared_sales *sales;
    const money_bank_bank *bank;
    int64_t now_utc;
    int32_t night;
    bool to_sold;
    bool to_costs;
    bool costs_here;
    bool left_out;
} view_money_sheet_read;

extern const rows_table view_money_sheet_night_table;
extern const rows_table view_money_sheet_tips_table;

__attribute__((warn_unused_result)) bool view_money_sheet_is_before(const view_money_sheet_read *read);
__attribute__((warn_unused_result)) bool view_money_sheet_night_collect(const view_money_sheet_read *read, unsigned char *place, uint32_t capacity,
                                                                        uint32_t *bytes);
__attribute__((warn_unused_result)) bool view_money_sheet_tips_collect(const view_money_sheet_read *read, unsigned char *place, uint32_t capacity,
                                                                       uint32_t *bytes);

#endif
