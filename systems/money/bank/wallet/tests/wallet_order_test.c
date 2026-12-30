#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/wallet/tests/wallet_bench.h"

enum { LISTED = 8, ARRIVALS = 5, LONGEST_NAME = 52 };

static const char longest_name[] = "Example Sound And Light Rental At The Old Port Gates";
static const unsigned arrival[ARRIVALS] = {90, 10, 70, 50, 30};

_Static_assert(sizeof longest_name - 1u == LONGEST_NAME, "the name fills its field");

static bool payee_put(unsigned number, unsigned previous, uint8_t flags) {
    bank_wallet_beneficiary payee = bench_beneficiary(number, previous, bench_iban(number));
    payee.flags = flags;
    return bench_put_beneficiary(&payee) == 1 && wallet_bench_only_kind(BANK_WALLET_BENEFICIARY_SET);
}

static bool friendly_put(unsigned number, const char *text) {
    return bench_put_name(number, BANK_NAME_FRIENDLY, text) == 1;
}

static unsigned number_of(const wallet_payee *payee) { return payee == NULL ? 0 : payee->account[1]; }

static void t_a_balance_between_two_others_changes_neither(ctest_t *test) {
    const bank_wallet_balance *listed[LISTED];
    CHECK(test, wallet_bench_open());
    for (size_t index = 0; index < ARRIVALS; index++) {
        bank_wallet_balance balance = bench_balance(arrival[index], INT64_C(1001) * arrival[index], BENCH_EUR, 0);
        CHECK_EQ_U64(test, bench_put_balance(&balance), 1);
    }
    CHECK_EQ_U64(test, wallet_balances(wallet_bench_book(), listed, LISTED), ARRIVALS);
    for (size_t index = 0; index < ARRIVALS; index++) {
        uint64_t wallet = 10 + 20 * index;
        bank_wallet_balance wanted = bench_balance(wallet, INT64_C(1001) * (int64_t)wallet, BENCH_EUR, 0);
        CHECK_EQ_MEM(test, listed[index], sizeof wanted, &wanted, sizeof wanted);
    }
    CHECK_EQ_U64(test, wallet_primary(wallet_bench_book(), BENCH_EUR)->wallet, 10);
    CHECK_EQ_U64(test, wallet_balances(wallet_bench_book(), listed, 1), 1);
    CHECK_EQ_U64(test, listed[0]->wallet, 10);
}

static bool two_named_payees(void) {
    return wallet_bench_open() && payee_put(10, 9, 0) && payee_put(30, 29, 0) &&
           friendly_put(10, "Ice supplier") && friendly_put(30, "Sound rental");
}

static void t_a_new_payee_between_two_others_takes_no_name_of_theirs(ctest_t *test) {
    CHECK(test, two_named_payees());
    CHECK(test, payee_put(20, 19, 0));
    CHECK(test, wallet_bench_is(wallet_payee_friendly(bench_payee(20)), ""));
    CHECK(test, wallet_bench_is(wallet_payee_iban(bench_payee(20)), bench_iban(20)));
    CHECK(test, wallet_bench_is(wallet_payee_friendly(bench_payee(10)), "Ice supplier"));
    CHECK(test, wallet_bench_is(wallet_payee_friendly(bench_payee(30)), "Sound rental"));
    CHECK(test, wallet_bench_is(wallet_payee_iban(bench_payee(30)), bench_iban(30)));
    CHECK(test, bench_refold_same());
}

static void t_a_shorter_name_leaves_nothing_of_the_longer_one(ctest_t *test) {
    static const char after[LONGEST_NAME] = "Ice";
    CHECK(test, wallet_bench_open());
    CHECK(test, payee_put(1, 0, 0) && friendly_put(1, longest_name));
    CHECK(test, wallet_bench_is(wallet_payee_friendly(bench_payee(1)), longest_name));
    CHECK(test, friendly_put(1, "Ice"));
    CHECK_EQ_MEM(test, bench_payee(1)->friendly, LONGEST_NAME, after, sizeof after);
    CHECK(test, bench_payee(1)->name_len == 0);
}

static void t_payees_with_a_shared_beginning_stand_shortest_first(ctest_t *test) {
    const wallet_payee *listed[LISTED];
    CHECK(test, wallet_bench_open());
    CHECK(test, payee_put(1, 0, 0) && payee_put(2, 1, 0) && payee_put(3, 2, 0) && payee_put(4, 3, 0));
    CHECK(test, friendly_put(1, "Ice supplier") && friendly_put(2, "Icf") && friendly_put(3, "Ice"));
    CHECK_EQ_U64(test, wallet_payees(wallet_bench_book(), false, listed, LISTED), 4);
    CHECK_EQ_U64(test, number_of(listed[0]), 4);
    CHECK_EQ_U64(test, number_of(listed[1]), 3);
    CHECK_EQ_U64(test, number_of(listed[2]), 1);
    CHECK_EQ_U64(test, number_of(listed[3]), 2);
}

static void first_payees(ctest_t *test, size_t cap) {
    const wallet_payee *listed[LISTED] = {NULL};
    CHECK_EQ_U64(test, wallet_payees(wallet_bench_book(), false, listed, cap), cap);
    for (size_t index = 0; index < LISTED; index++) {
        CHECK_EQ_U64(test, number_of(listed[index]), index < cap ? 10 + 20 * index : 0);
    }
}

static void t_a_short_list_holds_the_first_payees_and_nothing_behind(ctest_t *test) {
    static const char *const names[ARRIVALS] = {"Eel", "Ale", "Dye", "Cup", "Bun"};
    CHECK(test, wallet_bench_open());
    for (size_t index = 0; index < ARRIVALS; index++) {
        CHECK(test, payee_put(arrival[index], arrival[index] - 1u, 0) && friendly_put(arrival[index], names[index]));
    }
    for (size_t cap = 1; cap <= ARRIVALS; cap++) first_payees(test, cap);
}

static void newest_txns(ctest_t *test, size_t cap) {
    static const uint8_t wanted[ARRIVALS] = {30, 50, 10, 70, 90};
    const wallet_range range = {BENCH_TIME, BENCH_TIME + BENCH_HOUR};
    const bank_wallet_txn *listed[LISTED] = {NULL};
    CHECK_EQ_U64(test, wallet_txns_between(wallet_bench_book(), &range, listed, cap), cap);
    for (size_t index = 0; index < cap; index++) CHECK_EQ_U64(test, listed[index]->txn_id[1], wanted[index]);
    CHECK(test, listed[cap] == NULL);
}

static void t_a_short_list_holds_the_newest_transactions_and_nothing_behind(ctest_t *test) {
    static const uint8_t minutes[ARRIVALS] = {1, 2, 1, 3, 3};
    CHECK(test, wallet_bench_open());
    for (size_t index = 0; index < ARRIVALS; index++) {
        bank_wallet_txn txn = bench_txn(arrival[index], BENCH_TIME + 60 * minutes[index], 100);
        CHECK_EQ_U64(test, bench_put_txn(&txn), 1);
    }
    for (size_t cap = 1; cap <= ARRIVALS; cap++) newest_txns(test, cap);
}

static void t_an_archived_payee_that_is_gone_stays_archived(ctest_t *test) {
    bank_wallet_beneficiary end = wallet_bench_end(0);
    CHECK(test, wallet_bench_open());
    CHECK(test, payee_put(1, 0, 1) && payee_put(2, 1, 0));
    CHECK_EQ_U64(test, bench_put_beneficiary(&end), 2);
    CHECK_EQ_U64(test, bench_fact_beneficiary(0).flags, 3);
    CHECK_EQ_U64(test, bench_fact_beneficiary(1).flags, 2);
    CHECK_EQ_U64(test, bench_payee(1)->flags, 3);
    CHECK_EQ_U64(test, bench_payee(2)->flags, 2);
}

static void t_the_first_payee_is_found_by_its_iban_and_a_damaged_one_by_none(ctest_t *test) {
    wallet_payee *stored = &wallet_bench_image()->payees[0];
    CHECK(test, wallet_bench_open());
    CHECK(test, payee_put(1, 0, 0) && payee_put(2, 1, 0));
    CHECK_EQ_U64(test, number_of(wallet_payee_by_iban(wallet_bench_book(), core_str_from_cstr(bench_iban(1)))), 1);
    CHECK(test, wallet_bench_open());
    wallet_bench_image()->n_payees = 1;
    wallet_bench_account(stored->account, 1);
    CHECK(test, wallet_bench_preset());
    CHECK(test, wallet_payee_by_iban(wallet_bench_book(), core_str_from_cstr("")) == NULL);
    CHECK(test, wallet_payee_by_iban(wallet_bench_book(), (core_str_t){bench_iban(1), 0}) == NULL);
}

CTEST_SUITE("wallet_order",
    {"a_balance_between_two_others_changes_neither", t_a_balance_between_two_others_changes_neither},
    {"a_new_payee_between_two_others_takes_no_name_of_theirs", t_a_new_payee_between_two_others_takes_no_name_of_theirs},
    {"a_shorter_name_leaves_nothing_of_the_longer_one", t_a_shorter_name_leaves_nothing_of_the_longer_one},
    {"payees_with_a_shared_beginning_stand_shortest_first", t_payees_with_a_shared_beginning_stand_shortest_first},
    {"a_short_list_holds_the_first_payees_and_nothing_behind", t_a_short_list_holds_the_first_payees_and_nothing_behind},
    {"a_short_list_holds_the_newest_transactions_and_nothing_behind",
     t_a_short_list_holds_the_newest_transactions_and_nothing_behind},
    {"an_archived_payee_that_is_gone_stays_archived", t_an_archived_payee_that_is_gone_stays_archived},
    {"the_first_payee_is_found_by_its_iban_and_a_damaged_one_by_none",
     t_the_first_payee_is_found_by_its_iban_and_a_damaged_one_by_none})
