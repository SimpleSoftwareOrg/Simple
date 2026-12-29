#ifndef SYSTEMS_MONEY_MONEY_VIEW_MONEY_TESTS_VIEW_MONEY_SHEET_KIT_H
#define SYSTEMS_MONEY_MONEY_VIEW_MONEY_TESTS_VIEW_MONEY_SHEET_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_money/view_money_night_sheet.h"

enum { SHEET_KIT_NIGHT = 20834, SHEET_KIT_JSON_BYTES = 16384 };

typedef struct sheet_kit_money {
    int64_t bar;
    int64_t door;
    int64_t other_register;
    int64_t cash;
    int64_t card;
    int64_t other_pay;
    int64_t tip;
} sheet_kit_money;

void sheet_kit_reset(void);
__attribute__((warn_unused_result)) money_sales_shared_sales *sheet_kit_sales(void);
__attribute__((warn_unused_result)) money_bank_bank *sheet_kit_bank(void);
__attribute__((warn_unused_result)) money_sales_shared_night *sheet_kit_night(int32_t night, uint8_t source, const sheet_kit_money *money);
void sheet_kit_taken_up_to(int32_t night);
void sheet_kit_terminal(int32_t night, int64_t tip_cents);
__attribute__((warn_unused_result)) view_money_sheet_read sheet_kit_asked(int32_t night);
__attribute__((warn_unused_result)) const char *sheet_kit_written(const view_money_sheet_read *read);
__attribute__((warn_unused_result)) const char *sheet_kit_tips(const view_money_sheet_read *read);
__attribute__((warn_unused_result)) bool sheet_kit_says(const char *json, const char *words);

#endif
