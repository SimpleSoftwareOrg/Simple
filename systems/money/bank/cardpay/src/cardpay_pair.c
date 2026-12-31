#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/money/bank/cardpay/src/cardpay_glue.h"

enum { NO_RECEIPT = CARDPAY_NIGHT_RECEIPTS_MAX };

static const uint64_t cardpay_match_night_s = UINT64_MAX;

static void list_viva(const money_bank_bank *bank, cardpay_match *match) {
    money_bank_sale_list list = {.out = match->viva, .cap = CARDPAY_NIGHT_SALES_MAX, .found = 0};
    size_t listed = money_bank_till_sales(bank, match->night, &list);
    match->viva_sales = core_at_most_u32(listed, CARDPAY_NIGHT_SALES_MAX);
    if (list.found > listed) match->truncated = 1;
}

static bool pairs_by_card(const money_sales_shared_kept *receipt) {
    return receipt->kind == MONEY_RECEIPT_SALE && receipt->card_cents > 0;
}

static void list_fiscal(const money_sales_shared_sales *sales, cardpay_match *match) {
    const money_sales_shared_night *record = money_sales_shared_night_of(sales, match->night);
    size_t given;
    uint32_t listed;
    uint32_t kept = 0;
    if (record == NULL) return;
    given = money_sales_shared_night_receipts(sales, match->night, match->fiscal, CARDPAY_NIGHT_RECEIPTS_MAX);
    listed = core_at_most_u32(given, CARDPAY_NIGHT_RECEIPTS_MAX);
    for (size_t position = 0; position < listed; position++) {
        if (!pairs_by_card(match->fiscal[position])) continue;
        match->fiscal[kept] = match->fiscal[position];
        kept++;
    }
    for (size_t position = kept; position < listed; position++) match->fiscal[position] = NULL;
    match->fiscal_receipts = kept;
    if ((uint64_t)record->receipts + record->refunds > listed) match->truncated = 1;
}

static uint64_t distance_s(int64_t left, int64_t right) {
    return left >= right ? (uint64_t)left - (uint64_t)right : (uint64_t)right - (uint64_t)left;
}

static size_t nearest_receipt(const cardpay_match *match, const bank_cardpay_sale *sale, uint64_t window_s) {
    size_t best = NO_RECEIPT;
    uint64_t best_distance = 0;
    for (size_t position = 0; position < match->fiscal_receipts; position++) {
        const money_sales_shared_kept *receipt = match->fiscal[position];
        uint64_t distance;
        if (match->fiscal_pair[position] != 0 || receipt->card_cents != sale->amount_cents) continue;
        distance = distance_s(receipt->complete_utc, sale->ins_utc);
        if (distance > window_s) continue;
        if (best == NO_RECEIPT || distance < best_distance) {
            best = position;
            best_distance = distance;
        }
    }
    return best;
}

static uint32_t pair_round(cardpay_match *match, uint64_t window_s) {
    uint32_t paired = 0;
    for (uint32_t sale_at = 0; sale_at < match->viva_sales; sale_at++) {
        size_t receipt_at;
        if (match->viva_pair[sale_at] != 0) continue;
        receipt_at = nearest_receipt(match, match->viva[sale_at], window_s);
        if (receipt_at == NO_RECEIPT) continue;
        match->viva_pair[sale_at] = core_at_most_u16(receipt_at + 1u, CARDPAY_NIGHT_RECEIPTS_MAX);
        match->fiscal_pair[receipt_at] = core_at_most_u16(sale_at + 1u, CARDPAY_NIGHT_SALES_MAX);
        paired++;
    }
    return paired;
}

static void count_viva_left(cardpay_match *match) {
    for (uint32_t position = 0; position < match->viva_sales; position++) {
        if (match->viva_pair[position] != 0) continue;
        match->viva_left++;
        match->viva_left_cents += match->viva[position]->amount_cents;
    }
}

static void count_fiscal_left(cardpay_match *match) {
    for (uint32_t position = 0; position < match->fiscal_receipts; position++) {
        if (match->fiscal_pair[position] != 0) continue;
        match->fiscal_left++;
        match->fiscal_left_cents += match->fiscal[position]->card_cents;
    }
}

static bool pairs_remain(const cardpay_match *match) {
    uint32_t paired = match->matched_near + match->matched_far;
    return paired < match->viva_sales && paired < match->fiscal_receipts;
}

void cardpay_pair_whole_night(const money_bank_bank *bank, const money_sales_shared_sales *sales, cardpay_match *match) {
    list_viva(bank, match);
    list_fiscal(sales, match);
    match->matched_near = pair_round(match, CARDPAY_MATCH_NEAR_S);
    match->matched_far = pair_round(match, CARDPAY_MATCH_FAR_S);
    if (pairs_remain(match)) match->matched_late = pair_round(match, cardpay_match_night_s);
    count_viva_left(match);
    count_fiscal_left(match);
}
