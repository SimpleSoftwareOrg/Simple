#include "systems/money/bank/wallet/src/wallet_glue.h"

static size_t kept_slot(size_t count, size_t cap) {
    return count < cap ? count : cap - 1u;
}

static size_t grown(size_t count, size_t cap) {
    return count < cap ? count + 1u : count;
}

static bool payee_before(const wallet_payee *left, const wallet_payee *right) {
    int order = wallet_text_order(wallet_payee_friendly(left), wallet_payee_friendly(right));
    if (order == 0) order = wallet_text_order(wallet_payee_name(left), wallet_payee_name(right));
    if (order == 0) order = wallet_account_order(left->account, right->account);
    return order < 0;
}

static size_t payee_insert(const wallet_payee **out, size_t count, size_t cap, const wallet_payee *payee) {
    size_t place = count;
    while (place > 0 && payee_before(payee, out[place - 1u])) place--;
    if (place >= cap) return count;
    for (size_t slot = kept_slot(count, cap); slot > place; slot--) out[slot] = out[slot - 1u];
    out[place] = payee;
    return grown(count, cap);
}

static bool payee_listed(const wallet_payee *payee, bool with_archived) {
    if ((payee->flags & BANK_BENEFICIARY_GONE) != 0) return false;
    return with_archived || (payee->flags & BANK_BENEFICIARY_ARCHIVED) == 0;
}

size_t wallet_payees(const wallet_book *book, bool with_archived, const wallet_payee **out, size_t cap) {
    uint32_t used;
    size_t count = 0;
    if (book == NULL || out == NULL || cap == 0) return 0;
    used = wallet_payees_used(book);
    for (uint32_t index = 0; index < used; index++) {
        if (payee_listed(&book->payees[index], with_archived)) count = payee_insert(out, count, cap, &book->payees[index]);
    }
    return count;
}

static bool txn_before(const bank_wallet_txn *left, const bank_wallet_txn *right) {
    if (left->created_utc != right->created_utc) return left->created_utc > right->created_utc;
    return wallet_account_order(left->txn_id, right->txn_id) < 0;
}

static size_t txn_insert(const bank_wallet_txn **out, size_t count, size_t cap, const bank_wallet_txn *txn) {
    size_t place = count;
    while (place > 0 && txn_before(txn, out[place - 1u])) place--;
    if (place >= cap) return count;
    for (size_t slot = kept_slot(count, cap); slot > place; slot--) out[slot] = out[slot - 1u];
    out[place] = txn;
    return grown(count, cap);
}

static bool txn_inside(const bank_wallet_txn *txn, const wallet_range *range) {
    return txn->created_utc >= range->from_utc && txn->created_utc < range->to_utc;
}

size_t wallet_txns_between(const wallet_book *book, const wallet_range *range, const bank_wallet_txn **out, size_t cap) {
    uint32_t used;
    size_t count = 0;
    if (book == NULL || range == NULL || out == NULL || cap == 0) return 0;
    used = wallet_txns_used(book);
    for (uint32_t index = 0; index < used; index++) {
        if (txn_inside(&book->txns[index], range)) count = txn_insert(out, count, cap, &book->txns[index]);
    }
    return count;
}

wallet_tally wallet_txns_tally(const wallet_book *book, const wallet_range *range) {
    wallet_tally tally = {.oldest_utc = 0, .count = 0};
    uint32_t used;
    if (book == NULL || range == NULL) return tally;
    used = wallet_txns_used(book);
    for (uint32_t index = 0; index < used; index++) {
        const bank_wallet_txn *txn = &book->txns[index];
        if (!txn_inside(txn, range)) continue;
        if (tally.count == 0 || txn->created_utc < tally.oldest_utc) tally.oldest_utc = txn->created_utc;
        tally.count++;
    }
    return tally;
}
