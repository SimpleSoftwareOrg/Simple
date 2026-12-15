#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/convert/money/old/old_bank.h"

static void t_cardpay_kinds_and_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_CARDPAY_PUT_SALE, 3072);
    CHECK_EQ_U64(test, OLD_CARDPAY_PUT_TAKEN_UP_TO, 3073);
    CHECK_EQ_U64(test, OLD_CARDPAY_SALE_SET, 3136);
    CHECK_EQ_U64(test, OLD_CARDPAY_TAKEN_UP_TO, 3137);
    CHECK_EQ_U64(test, OLD_CARDPAY_REJECTED, 3138);
    CHECK_EQ_U64(test, sizeof(old_cardpay_sale_t), 48);
    CHECK_EQ_U64(test, offsetof(old_cardpay_sale_t, amount_cents), 28);
    CHECK_EQ_U64(test, offsetof(old_cardpay_sale_t, commission_cents), 36);
    CHECK_EQ_U64(test, offsetof(old_cardpay_sale_t, status), 44);
    CHECK_EQ_U64(test, sizeof(old_cardpay_taken_up_to_t), 8);
    CHECK_EQ_U64(test, sizeof(old_cardpay_rejected_t), 24);
    CHECK_EQ_U64(test, offsetof(old_cardpay_rejected_t, command), 20);
    CHECK_EQ_U64(test, offsetof(old_cardpay_rejected_t, reason), 22);
}

static void t_wallet_kinds_and_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_WALLET_PUT_BALANCE, 3080);
    CHECK_EQ_U64(test, OLD_WALLET_PUT_TXN, 3083);
    CHECK_EQ_U64(test, OLD_WALLET_BALANCE_SET, 3144);
    CHECK_EQ_U64(test, OLD_WALLET_BENEFICIARY_SET, 3145);
    CHECK_EQ_U64(test, OLD_WALLET_BENEFICIARY_NAMED, 3146);
    CHECK_EQ_U64(test, OLD_WALLET_TXN_SET, 3147);
    CHECK_EQ_U64(test, OLD_WALLET_REJECTED, 3148);
    CHECK_EQ_U64(test, sizeof(old_wallet_balance_t), 48);
    CHECK_EQ_U64(test, offsetof(old_wallet_balance_t, overdraft_cents), 24);
    CHECK_EQ_U64(test, sizeof(old_wallet_beneficiary_t), 72);
    CHECK_EQ_U64(test, offsetof(old_wallet_beneficiary_t, iban_len), 66);
    CHECK_EQ_U64(test, sizeof(old_wallet_name_t), 72);
    CHECK_EQ_U64(test, offsetof(old_wallet_name_t, text), 20);
    CHECK_EQ_U64(test, sizeof(old_wallet_txn_t), 72);
    CHECK_EQ_U64(test, offsetof(old_wallet_txn_t, balance_after_cents), 32);
    CHECK_EQ_U64(test, offsetof(old_wallet_txn_t, text), 52);
    CHECK_EQ_U64(test, sizeof(old_wallet_rejected_t), 24);
    CHECK_EQ_U64(test, offsetof(old_wallet_rejected_t, command), 16);
}

static void t_payreq_kinds_and_layouts_match_the_old(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_PAYREQ_REQUEST, 3088);
    CHECK_EQ_U64(test, OLD_PAYREQ_CANCEL, 3091);
    CHECK_EQ_U64(test, OLD_PAYREQ_ADDED, 3152);
    CHECK_EQ_U64(test, OLD_PAYREQ_REASON_SET, 3153);
    CHECK_EQ_U64(test, OLD_PAYREQ_PAYMENT_MARKED, 3154);
    CHECK_EQ_U64(test, OLD_PAYREQ_CANCEL_RECORDED, 3155);
    CHECK_EQ_U64(test, OLD_PAYREQ_REJECTED, 3156);
    CHECK_EQ_U64(test, OLD_PAYREQ_FIELD_REASON, 1);
    CHECK_EQ_U64(test, sizeof(old_payreq_request_t), 72);
    CHECK_EQ_U64(test, offsetof(old_payreq_request_t, requested_utc), 8);
    CHECK_EQ_U64(test, offsetof(old_payreq_request_t, reason_len), 24);
    CHECK_EQ_U64(test, offsetof(old_payreq_request_t, iban), 28);
    CHECK_EQ_U64(test, offsetof(old_payreq_request_t, reserved2), 62);
    CHECK_EQ_U64(test, sizeof(old_payreq_paid_t), 40);
    CHECK_EQ_U64(test, offsetof(old_payreq_paid_t, marked_utc), 8);
    CHECK_EQ_U64(test, offsetof(old_payreq_paid_t, txn), 24);
    CHECK_EQ_U64(test, sizeof(old_payreq_cancel_t), 16);
    CHECK_EQ_U64(test, sizeof(old_payreq_rejected_t), 16);
    CHECK_EQ_U64(test, offsetof(old_payreq_rejected_t, command), 4);
    CHECK_EQ_U64(test, offsetof(old_payreq_rejected_t, reason), 6);
}

CTEST_SUITE("money_convert_bank_layout", {"cardpay_kinds_and_layouts_match_the_old", t_cardpay_kinds_and_layouts_match_the_old},
            {"wallet_kinds_and_layouts_match_the_old", t_wallet_kinds_and_layouts_match_the_old},
            {"payreq_kinds_and_layouts_match_the_old", t_payreq_kinds_and_layouts_match_the_old})
