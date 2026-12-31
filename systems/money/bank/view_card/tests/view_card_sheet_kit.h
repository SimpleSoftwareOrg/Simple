#ifndef SYSTEMS_MONEY_BANK_VIEW_CARD_TESTS_VIEW_CARD_SHEET_KIT_H
#define SYSTEMS_MONEY_BANK_VIEW_CARD_TESTS_VIEW_CARD_SHEET_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_card/view_card_sheet.h"

enum { CARD_SHEET_KIT_NIGHT = 20834, CARD_SHEET_KIT_JSON_BYTES = 16384 };

void card_sheet_kit_reset(void);
void card_sheet_kit_set_night(int32_t night);
__attribute__((warn_unused_result)) money_bank_bank *card_sheet_kit_bank(void);
__attribute__((warn_unused_result)) money_sales_shared_sales *card_sheet_kit_sales(void);
__attribute__((warn_unused_result)) view_card_sheet_work *card_sheet_kit_work(void);
void card_sheet_kit_sale(uint32_t number, int64_t offset_s, int32_t amount_cents);
void card_sheet_kit_receipt(uint32_t number, int64_t offset_s, int32_t card_cents);
void card_sheet_kit_final(int32_t night);
__attribute__((warn_unused_result)) int64_t card_sheet_kit_evening(int32_t night);
__attribute__((warn_unused_result)) view_card_sheet_read card_sheet_kit_asked(int32_t night);
__attribute__((warn_unused_result)) const char *card_sheet_kit_written(const view_card_sheet_read *read);
__attribute__((warn_unused_result)) bool card_sheet_kit_rest(const view_card_sheet_read *read, uint64_t *missing_rest,
                                                              uint64_t *extra_rest);
__attribute__((warn_unused_result)) bool card_sheet_kit_says(const char *json, const char *words);

#endif
