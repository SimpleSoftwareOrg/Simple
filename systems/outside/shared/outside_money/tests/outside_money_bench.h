#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_TESTS_OUTSIDE_MONEY_BENCH_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_TESTS_OUTSIDE_MONEY_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "lib/ds/slotindex/tests/slotindex_kit.h"
#include "systems/outside/shared/outside_money/outside_money.h"

enum {
    BENCH_FACT_COUNT = 21,
    BENCH_FIRST_ITEM = 18,
    BENCH_SAMPLE_BYTES = 128,
    BENCH_HOT = 10,
    BENCH_SOFT = 11,
    BENCH_NEW_GROUP = 20,
    BENCH_NIGHT = 20500,
    BENCH_EUR = 978,
    BENCH_BGN = 975
};

static const int64_t BENCH_NOW = 1830000000;

typedef struct outside_money_bench_sample {
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char bytes[BENCH_SAMPLE_BYTES];
} outside_money_bench_sample;

__attribute__((warn_unused_result)) bool outside_money_bench_open(void);
__attribute__((warn_unused_result)) bool outside_money_bench_reset(void);
__attribute__((warn_unused_result)) evtest_kit *outside_money_bench_kit(void);
__attribute__((warn_unused_result)) const outside_money_money *outside_money_bench_state(void);
__attribute__((warn_unused_result)) uint32_t outside_money_bench_bucket(const void *rows, uint32_t slot);
void outside_money_bench_index(outside_money_money *image);
__attribute__((warn_unused_result)) evtest_rc outside_money_bench_preset(const outside_money_money *image);
__attribute__((warn_unused_result)) outside_money_money *outside_money_bench_state_to_change(void);
void outside_money_bench_refusing(bool value);
__attribute__((warn_unused_result)) evtest_rc outside_money_bench_fold(uint16_t kind, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc outside_money_bench_fold_stored(uint16_t kind, const void *bytes, uint32_t length, bool stored);
void outside_money_bench_fold_direct(outside_money_money *state, uint16_t kind, const void *bytes);
__attribute__((warn_unused_result)) evtest_rc outside_money_bench_step(uint16_t kind, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) uint16_t outside_money_bench_kind(unsigned index);
void outside_money_bench_sample_of(unsigned index, outside_money_bench_sample *sample);
__attribute__((warn_unused_result)) bool outside_money_bench_fold_sample(unsigned index);
__attribute__((warn_unused_result)) bool outside_money_bench_is(core_str_t value, const char *expected);

__attribute__((warn_unused_result)) pos_group outside_money_bench_group(uint32_t group, const char *name, uint8_t flags);
__attribute__((warn_unused_result)) bool outside_money_bench_group_set(uint32_t group, const char *name, uint8_t flags);
__attribute__((warn_unused_result)) bool outside_money_bench_menu(void);
__attribute__((warn_unused_result)) bool outside_money_bench_listed(uint32_t group, int32_t order, uint8_t flags);
__attribute__((warn_unused_result)) bool outside_money_bench_group_drop(uint16_t kind, uint32_t group);
__attribute__((warn_unused_result)) pos_category_change_set outside_money_bench_category(uint32_t change, uint32_t group, uint8_t kind, const char *name);
__attribute__((warn_unused_result)) bool outside_money_bench_category_set(const pos_category_change_set *change);
__attribute__((warn_unused_result)) bool outside_money_bench_category_add(uint32_t change, const char *name);
__attribute__((warn_unused_result)) bool outside_money_bench_category_result(uint32_t change, uint32_t group, uint32_t pos_group, uint8_t outcome);
__attribute__((warn_unused_result)) bool outside_money_bench_failure(uint16_t kind, uint32_t change, const char *reason);

__attribute__((warn_unused_result)) pos_change_set outside_money_bench_change(uint32_t change, uint32_t key, uint8_t kind, uint32_t group);
__attribute__((warn_unused_result)) bool outside_money_bench_change_set(const pos_change_set *change);
__attribute__((warn_unused_result)) bool outside_money_bench_change_named(uint32_t change, const char *name);
__attribute__((warn_unused_result)) bool outside_money_bench_applied(uint32_t change, uint32_t key, uint32_t pos_id, uint8_t outcome);
__attribute__((warn_unused_result)) pos_item_set outside_money_bench_item(uint32_t key, uint32_t pos_id, const char *inv);
__attribute__((warn_unused_result)) bool outside_money_bench_item_set(const pos_item_set *item);
__attribute__((warn_unused_result)) bool outside_money_bench_pulled(uint32_t key, uint32_t pos_id);
__attribute__((warn_unused_result)) bool outside_money_bench_item_drop(uint16_t kind, uint32_t key);

__attribute__((warn_unused_result)) money_sales_receipt outside_money_bench_receipt(uint32_t receipt, uint8_t status, int32_t night);
__attribute__((warn_unused_result)) bool outside_money_bench_receipt_set(const money_sales_receipt *receipt);
__attribute__((warn_unused_result)) bool outside_money_bench_sales_mark(int64_t up_to_utc);
__attribute__((warn_unused_result)) bank_cardpay_sale outside_money_bench_sale(unsigned number, int64_t ins_utc);
__attribute__((warn_unused_result)) bool outside_money_bench_sale_set(const bank_cardpay_sale *sale);
__attribute__((warn_unused_result)) bool outside_money_bench_card_mark(int64_t up_to_utc);
__attribute__((warn_unused_result)) bank_wallet_balance outside_money_bench_balance(uint64_t wallet, uint16_t currency, uint8_t primary);
__attribute__((warn_unused_result)) bool outside_money_bench_balance_set(const bank_wallet_balance *balance);
__attribute__((warn_unused_result)) bank_wallet_txn outside_money_bench_txn(unsigned number, int64_t created_utc);
__attribute__((warn_unused_result)) bool outside_money_bench_txn_set(const bank_wallet_txn *txn);

#endif
