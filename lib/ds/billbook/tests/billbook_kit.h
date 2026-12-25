#ifndef LIB_DS_BILLBOOK_TESTS_BILLBOOK_KIT_H
#define LIB_DS_BILLBOOK_TESTS_BILLBOOK_KIT_H

#include "lib/ds/billbook/billbook.h"

enum { BILLBOOK_KIT_START_S = 1000000, BILLBOOK_KIT_SELLER = 7, BILLBOOK_KIT_FISCAL = 10000001 };

extern billbook billbook_kit_book;
extern int64_t billbook_kit_now_s;

void billbook_kit_begin(void);
billbook_step billbook_kit_step(billbook_kind kind, uint32_t bill);
billbook_answer billbook_kit_apply(const billbook_step *step);
uint32_t billbook_kit_open(void);
billbook_answer billbook_kit_sell(uint32_t bill, int32_t price_cents, uint16_t pieces);
billbook_answer billbook_kit_give(uint32_t bill, uint8_t reason);
billbook_step billbook_kit_payment(uint32_t bill, billbook_way way);
billbook_answer billbook_kit_pay(uint32_t bill, billbook_way way);
billbook_step billbook_kit_receipt(uint32_t bill, uint16_t attempt, uint32_t receipt);
billbook_answer billbook_kit_close(uint32_t bill, uint32_t receipt);
billbook_answer billbook_kit_trouble(uint32_t bill, uint16_t attempt, uint8_t problem);
uint8_t billbook_kit_state(uint32_t bill);
uint32_t billbook_kit_paying(void);

#endif
