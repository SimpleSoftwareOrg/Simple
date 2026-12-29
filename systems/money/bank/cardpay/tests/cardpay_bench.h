#ifndef SYSTEMS_MONEY_BANK_CARDPAY_TESTS_CARDPAY_BENCH_H
#define SYSTEMS_MONEY_BANK_CARDPAY_TESTS_CARDPAY_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/bank/cardpay/cardpay.h"

enum {
    BENCH_NIGHT = 20792,
    BENCH_EVENING_S = 36000,
    BENCH_SYSTEM = 2,
    BENCH_NOW = 1795000000,
    BENCH_STEP_FAILED = 1000,
    BENCH_NO_KIND = 0xFFFF,
    BENCH_MICROSECONDS = 1000000,
    BENCH_TERMINAL = 16001
};

__attribute__((warn_unused_result)) bool cardpay_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *cardpay_bench_kit(void);
__attribute__((warn_unused_result)) const money_bank_bank *cardpay_bench_bank(void);
__attribute__((warn_unused_result)) bool cardpay_bench_preset(const money_bank_bank *image);
void cardpay_bench_refusing(bool value);
void cardpay_bench_set_time(int64_t time_us);
__attribute__((warn_unused_result)) bool cardpay_bench_refold_same(void);

__attribute__((warn_unused_result)) uint32_t cardpay_bench_send(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) uint32_t cardpay_bench_put_sale(const bank_cardpay_sale *sale);
__attribute__((warn_unused_result)) unsigned bench_put_mark(int64_t up_to_utc);
__attribute__((warn_unused_result)) bool bench_seed(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool bench_seed_sale(const bank_cardpay_sale *sale);
__attribute__((warn_unused_result)) bool bench_seed_mark(int64_t up_to_utc);

__attribute__((warn_unused_result)) uint32_t cardpay_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t cardpay_bench_kind(uint32_t index);
__attribute__((warn_unused_result)) int64_t cardpay_bench_time(uint32_t index);
__attribute__((warn_unused_result)) const unsigned char *cardpay_bench_payload(uint32_t index);
__attribute__((warn_unused_result)) bank_cardpay_rejected cardpay_bench_rejected(void);
__attribute__((warn_unused_result)) bank_cardpay_sale bench_sale_out(void);
__attribute__((warn_unused_result)) bool cardpay_bench_refused_with(uint32_t emitted, uint8_t reason);

__attribute__((warn_unused_result)) int64_t cardpay_bench_start(int32_t night);
__attribute__((warn_unused_result)) int64_t bench_evening(int32_t night);
void cardpay_bench_id(uint8_t sale_id[BANK_ID_BYTES], uint32_t number);
__attribute__((warn_unused_result)) bank_cardpay_sale bench_sale_at(uint32_t number, int64_t ins_utc, int32_t amount_cents);
__attribute__((warn_unused_result)) bank_cardpay_sale cardpay_bench_sale(uint32_t number, int32_t night, int32_t amount_cents);

#endif
