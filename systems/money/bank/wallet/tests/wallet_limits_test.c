#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"

enum {
    BALANCE_COMMAND = 1,
    PAYEE_COMMAND = 2,
    NAME_COMMAND = 3,
    TXN_COMMAND = 4,
    BAD_FIELD = 1,
    BAD_IBAN = 2,
    BAD_AMOUNT = 3,
    BAD_TIME = 4,
    UNKNOWN_PAYEE = 5,
    BOOK_FULL = 6
};

static const int64_t most_cents = INT64_C(2000000000);
static const char shortest_iban[] = "NO63XMPL0012345";
static const char longest_iban[] = "LC65QQQQ00000000000000000000000000";

static bool balance_taken(const bank_wallet_balance *balance) {
    return bench_put_balance(balance) == 1 && wallet_bench_only_kind(BANK_WALLET_BALANCE_SET);
}

static bool balance_refused(const bank_wallet_balance *balance, uint8_t reason) {
    return bench_put_balance(balance) == 1 && wallet_bench_only_rejected(BALANCE_COMMAND, reason);
}

static bool txn_taken(const bank_wallet_txn *txn) {
    return bench_put_txn(txn) == 1 && wallet_bench_only_kind(BANK_WALLET_TXN_SET);
}

static bool txn_refused(const bank_wallet_txn *txn, uint8_t reason) {
    return bench_put_txn(txn) == 1 && wallet_bench_only_rejected(TXN_COMMAND, reason);
}

static bool payee_taken(const bank_wallet_beneficiary *payee) {
    return bench_put_beneficiary(payee) == 1 && wallet_bench_only_kind(BANK_WALLET_BENEFICIARY_SET);
}

static bool payee_refused(const bank_wallet_beneficiary *payee, uint8_t reason) {
    return bench_put_beneficiary(payee) == 1 && wallet_bench_only_rejected(PAYEE_COMMAND, reason);
}

static void balance_field_ends(ctest_t *test, bank_wallet_balance *balance, int64_t *cents) {
    for (int sign = -1; sign <= 1; sign += 2) {
        *cents = sign * most_cents;
        CHECK(test, balance_taken(balance));
        *cents = sign * (most_cents + 1);
        CHECK(test, balance_refused(balance, BAD_AMOUNT));
    }
    *cents = 0;
}

static void t_a_balance_ends_at_twenty_million_to_the_cent(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(BENCH_WALLET_EUR, 0, BENCH_EUR, 1);
    CHECK(test, wallet_bench_open());
    balance_field_ends(test, &balance, &balance.amount_cents);
    balance_field_ends(test, &balance, &balance.available_cents);
    balance_field_ends(test, &balance, &balance.overdraft_cents);
}

static void txn_field_ends(ctest_t *test, bank_wallet_txn *txn, int64_t *cents) {
    for (int sign = -1; sign <= 1; sign += 2) {
        *cents = sign * most_cents;
        CHECK(test, txn_taken(txn));
        *cents = sign * (most_cents + 1);
        CHECK(test, txn_refused(txn, BAD_AMOUNT));
    }
    *cents = 0;
}

static void t_a_transaction_ends_at_twenty_million_to_the_cent(ctest_t *test) {
    bank_wallet_txn txn = bench_txn(1, BENCH_TIME, 0);
    CHECK(test, wallet_bench_open());
    txn_field_ends(test, &txn, &txn.amount_cents);
    txn_field_ends(test, &txn, &txn.balance_after_cents);
}

static void t_the_first_second_is_a_time(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(BENCH_WALLET_EUR, 100, BENCH_EUR, 1);
    bank_wallet_txn txn = bench_txn(1, 1, 100);
    CHECK(test, wallet_bench_open());
    balance.changed_utc = 1;
    CHECK(test, balance_taken(&balance));
    CHECK(test, txn_taken(&txn));
    balance.changed_utc = 0;
    CHECK(test, balance_refused(&balance, BAD_TIME));
    txn.created_utc = 0;
    CHECK(test, txn_refused(&txn, BAD_TIME));
}

static void t_a_currency_ends_at_999(ctest_t *test) {
    bank_wallet_balance balance = bench_balance(BENCH_WALLET_EUR, 100, 999, 1);
    bank_wallet_beneficiary payee = bench_beneficiary(1, 0, bench_iban(1));
    CHECK(test, wallet_bench_open());
    CHECK(test, balance_taken(&balance));
    balance.currency = 1000;
    CHECK(test, balance_refused(&balance, BAD_FIELD));
    payee.currency = 999;
    CHECK(test, payee_taken(&payee));
    payee.currency = 1000;
    CHECK(test, payee_refused(&payee, BAD_FIELD));
    payee.currency = 0;
    CHECK(test, payee_taken(&payee));
}

static void iban_kept(ctest_t *test, unsigned number, const char *iban) {
    bank_wallet_beneficiary payee = bench_beneficiary(number, number - 1u, iban);
    CHECK(test, payee_taken(&payee));
    CHECK(test, wallet_bench_is(wallet_payee_iban(bench_payee(number)), iban));
    CHECK(test, wallet_payee_by_iban(wallet_bench_book(), core_str_from_cstr(iban)) == bench_payee(number));
}

static void t_the_shortest_and_the_longest_iban_are_kept_whole(ctest_t *test) {
    bank_wallet_beneficiary payee = bench_beneficiary(3, 2, "NO63XMPL001234");
    CHECK(test, wallet_bench_open());
    iban_kept(test, 1, shortest_iban);
    iban_kept(test, 2, longest_iban);
    CHECK(test, payee_refused(&payee, BAD_IBAN));
    payee = bench_beneficiary(3, 2, "");
    CHECK(test, payee_refused(&payee, BAD_IBAN));
}

static void t_a_transaction_text_of_20_signs_is_kept_whole(ctest_t *test) {
    bank_wallet_txn txn = bench_txn(1, BENCH_TIME, 100);
    CHECK(test, wallet_bench_open());
    memset(txn.text, 'x', sizeof txn.text);
    txn.text_len = 20;
    CHECK(test, txn_taken(&txn));
    CHECK_EQ_MEM(test, &wallet_bench_book()->txns[0], sizeof txn, &txn, sizeof txn);
    txn.text_len = 21;
    CHECK(test, txn_refused(&txn, BAD_FIELD));
}

static void t_a_name_is_refused_with_its_own_numbers(ctest_t *test) {
    bank_wallet_beneficiary payee = bench_beneficiary(1, 0, bench_iban(1));
    CHECK(test, wallet_bench_open());
    CHECK(test, payee_taken(&payee));
    CHECK_EQ_U64(test, bench_put_name(2, BANK_NAME_FRIENDLY, "Ice"), 1);
    CHECK(test, wallet_bench_only_rejected(NAME_COMMAND, UNKNOWN_PAYEE));
    CHECK_EQ_U64(test, bench_put_name(1, 3, "Ice"), 1);
    CHECK(test, wallet_bench_only_rejected(NAME_COMMAND, BAD_FIELD));
}

static void t_the_ninth_wallet_and_the_129th_payee_are_refused_as_full(ctest_t *test) {
    CHECK(test, wallet_bench_open());
    for (uint64_t wallet = 1; wallet <= 8; wallet++) {
        bank_wallet_balance balance = bench_balance(wallet, 100, BENCH_EUR, 0);
        CHECK(test, balance_taken(&balance));
    }
    for (unsigned number = 1; number <= 128; number++) {
        bank_wallet_beneficiary payee = bench_beneficiary(number, number - 1u, bench_iban(number));
        CHECK(test, payee_taken(&payee));
    }
    CHECK(test, balance_refused(&(bank_wallet_balance){.wallet = 9, .changed_utc = 1, .currency = BENCH_EUR}, BOOK_FULL));
    CHECK(test, payee_refused(&(bank_wallet_beneficiary){.account = {9}, .prev_account = {8}, .iban = "NO63XMPL0012345", .iban_len = 15}, BOOK_FULL));
}

CTEST_SUITE("wallet_limits",
    {"a_balance_ends_at_twenty_million_to_the_cent", t_a_balance_ends_at_twenty_million_to_the_cent},
    {"a_transaction_ends_at_twenty_million_to_the_cent", t_a_transaction_ends_at_twenty_million_to_the_cent},
    {"the_first_second_is_a_time", t_the_first_second_is_a_time},
    {"a_currency_ends_at_999", t_a_currency_ends_at_999},
    {"the_shortest_and_the_longest_iban_are_kept_whole", t_the_shortest_and_the_longest_iban_are_kept_whole},
    {"a_transaction_text_of_20_signs_is_kept_whole", t_a_transaction_text_of_20_signs_is_kept_whole},
    {"a_name_is_refused_with_its_own_numbers", t_a_name_is_refused_with_its_own_numbers},
    {"the_ninth_wallet_and_the_129th_payee_are_refused_as_full",
     t_the_ninth_wallet_and_the_129th_payee_are_refused_as_full})
