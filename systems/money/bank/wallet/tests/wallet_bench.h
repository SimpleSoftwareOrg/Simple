#ifndef SYSTEMS_MONEY_BANK_WALLET_TESTS_WALLET_BENCH_H
#define SYSTEMS_MONEY_BANK_WALLET_TESTS_WALLET_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/bank/wallet/wallet.h"

enum {
    BENCH_NOW = 1795600000,
    BENCH_SYSTEM = 2,
    BENCH_NO_KIND = 0xFFFF,
    BENCH_STEP_FAILED = 1000,
    BENCH_EUR = 978,
    BENCH_BGN = 975,
    BENCH_IBANS = 8,
    BENCH_TIME = 1795000000,
    BENCH_HOUR = 3600,
    BENCH_WALLET_EUR = 4100123,
    BENCH_WALLET_BGN = 4100456
};

__attribute__((warn_unused_result)) bool wallet_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *wallet_bench_kit(void);
__attribute__((warn_unused_result)) const wallet_book *wallet_bench_book(void);
__attribute__((warn_unused_result)) wallet_book *wallet_bench_image(void);
__attribute__((warn_unused_result)) bool wallet_bench_preset(void);
void wallet_bench_refusing(bool value);
void wallet_bench_set_time(int64_t time_us);
__attribute__((warn_unused_result)) int64_t wallet_bench_step_time(void);

__attribute__((warn_unused_result)) evtest_rc wallet_bench_send(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool wallet_bench_fold_stored(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool bench_refold_same(void);

__attribute__((warn_unused_result)) uint32_t wallet_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t wallet_bench_kind(uint32_t index);
__attribute__((warn_unused_result)) int64_t wallet_bench_time(uint32_t index);
__attribute__((warn_unused_result)) const unsigned char *wallet_bench_payload(uint32_t index);
__attribute__((warn_unused_result)) uint32_t wallet_bench_length(uint32_t index);
__attribute__((warn_unused_result)) bank_wallet_rejected wallet_bench_rejected(void);
__attribute__((warn_unused_result)) uint8_t wallet_bench_reason(void);
__attribute__((warn_unused_result)) bank_wallet_beneficiary bench_fact_beneficiary(uint32_t index);
__attribute__((warn_unused_result)) bool wallet_bench_only_kind(uint16_t kind);
__attribute__((warn_unused_result)) bool wallet_bench_only_rejected(uint8_t command, uint8_t reason);

void wallet_bench_account(uint8_t account[BANK_ID_BYTES], uint32_t number);
__attribute__((warn_unused_result)) const char *bench_iban(uint32_t number);
__attribute__((warn_unused_result)) bank_wallet_balance bench_balance(uint64_t wallet, int64_t amount_cents, uint16_t currency, uint8_t primary);
__attribute__((warn_unused_result)) bank_wallet_beneficiary bench_beneficiary(uint32_t number, uint32_t previous, const char *iban);
__attribute__((warn_unused_result)) bank_wallet_beneficiary wallet_bench_end(uint32_t previous);
__attribute__((warn_unused_result)) bank_wallet_name bench_name(uint32_t number, uint8_t field, const char *text);
__attribute__((warn_unused_result)) bank_wallet_txn bench_txn(uint32_t number, int64_t created_utc, int64_t amount_cents);

__attribute__((warn_unused_result)) uint32_t bench_put_balance(const bank_wallet_balance *balance);
__attribute__((warn_unused_result)) uint32_t bench_put_beneficiary(const bank_wallet_beneficiary *beneficiary);
__attribute__((warn_unused_result)) uint32_t bench_put_name_of(const bank_wallet_name *name);
__attribute__((warn_unused_result)) uint32_t bench_put_name(uint32_t number, uint8_t field, const char *text);
__attribute__((warn_unused_result)) uint32_t bench_put_txn(const bank_wallet_txn *txn);
__attribute__((warn_unused_result)) uint32_t bench_pull(const uint32_t *numbers, size_t count);

__attribute__((warn_unused_result)) bool bench_seed_balance(const bank_wallet_balance *balance);
__attribute__((warn_unused_result)) bool bench_seed_beneficiary(const bank_wallet_beneficiary *beneficiary);
__attribute__((warn_unused_result)) bool bench_seed_name(const bank_wallet_name *name);
__attribute__((warn_unused_result)) bool bench_seed_txn(const bank_wallet_txn *txn);

__attribute__((warn_unused_result)) const wallet_payee *bench_payee(uint32_t number);
__attribute__((warn_unused_result)) bool wallet_bench_is(core_str_t text, const char *expected);

#endif
