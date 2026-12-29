#ifndef SYSTEMS_MONEY_BANK_CARDPAY_TESTS_CARDPAY_DIRECT_H
#define SYSTEMS_MONEY_BANK_CARDPAY_TESTS_CARDPAY_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/cardpay/tests/cardpay_bench.h"

enum { DIRECT_RECORDS = 4, DIRECT_RECORD_BYTES = 64 };

typedef struct direct_sink {
    uint16_t kinds[DIRECT_RECORDS];
    uint32_t lengths[DIRECT_RECORDS];
    unsigned char bytes[DIRECT_RECORDS][DIRECT_RECORD_BYTES];
    uint32_t reserves;
    uint32_t commits;
} direct_sink;

__attribute__((warn_unused_result)) money_bank_bank *direct_bank(void);
__attribute__((warn_unused_result)) money_sales_shared_sales *direct_sales(void);
void direct_reset(void);

__attribute__((warn_unused_result)) bool direct_fold_bank(uint16_t kind, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) bool direct_sale(const bank_cardpay_sale *sale);
__attribute__((warn_unused_result)) bool cardpay_direct_mark(int64_t up_to_utc);
__attribute__((warn_unused_result)) bool direct_fold_sales(uint16_t kind, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) money_sales_receipt direct_receipt(uint32_t receipt, int64_t complete_utc, int32_t card_cents);
__attribute__((warn_unused_result)) bool direct_put_receipt(const money_sales_receipt *receipt);
__attribute__((warn_unused_result)) bool direct_sales_mark(int64_t up_to_utc);

__attribute__((warn_unused_result)) const direct_sink *cardpay_direct_run(uint16_t kind, const void *payload, uint32_t bytes, const money_bank_bank *bank);
__attribute__((warn_unused_result)) bool cardpay_direct_only_rejected(const direct_sink *sink, uint8_t command, uint8_t reason);

#endif
