#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/view_card/src/view_card_glue.h"

enum { WALLET_NOTE_MAX = BANK_TXN_TEXT_MAX };

static const words_noun view_card_older = {"more transaction not shown.", "more transactions not shown."};

uint16_t view_card_currency_of(const view_card_subject *subject, size_t wallet_count, uint64_t wallet) {
    for (size_t position = 0; position < wallet_count; position++) {
        if (subject->scratch->balances[position]->wallet == wallet) return subject->scratch->balances[position]->currency;
    }
    return VIEW_CARD_CURRENCY_EUR;
}

static void view_card_put_txn(rows *builder, const bank_wallet_txn *txn, uint16_t currency) {
    core_str_t note = {txn->text, txn->text_len <= WALLET_NOTE_MAX ? txn->text_len : WALLET_NOTE_MAX};
    rows_begin(builder, VIEW_CARD_SHAPE_LINE);
    rows_literal(builder, "- ");
    words_put_time(builder, VIEW_CARD_KEY_TIME, bank_lines_clamped_moment(txn->created_utc), VIEW_CARD_UTC_OFFSET_S);
    rows_literal(builder, " ");
    view_card_put_signed_money(builder, txn->amount_cents, currency);
    rows_literal(builder, " | balance after ");
    view_card_put_money(builder, txn->balance_after_cents, currency);
    rows_literal(builder, " | type ");
    rows_unsigned(builder, VIEW_CARD_KEY_TYPE, txn->type);
    rows_literal(builder, "/");
    rows_unsigned(builder, VIEW_CARD_KEY_TYPE, txn->subtype);
    rows_literal(builder, " | ");
    view_card_put_text_or_dash(builder, VIEW_CARD_KEY_NOTE, note);
    rows_literal(builder, " | id ");
    words_put_uuid(builder, VIEW_CARD_KEY_ID, txn->txn_id);
    rows_literal(builder, "\n");
}

static int64_t view_card_day_start(int32_t day) {
    return eutime_local_to_utc(day, 0, VIEW_CARD_UTC_OFFSET_S);
}

static wallet_range view_card_txn_range(const bank_answered_card *answered) {
    bool from_given = (answered->dates_given & BANK_DATES_FROM) != 0;
    bool to_given = (answered->dates_given & BANK_DATES_TO) != 0;
    return (wallet_range){.from_utc = from_given ? view_card_day_start(answered->from_day) : 0,
                          .to_utc = to_given ? view_card_day_start(answered->to_day + 1) : INT64_MAX};
}

static wallet_tally view_card_tally_txns(const view_card_subject *subject, const wallet_range *range, size_t shown) {
    if (shown == VIEW_CARD_TXNS_SHOWN) return wallet_txns_tally(subject->wallet, range);
    if (shown == 0) return (wallet_tally){.oldest_utc = 0, .count = 0};
    return (wallet_tally){.oldest_utc = subject->scratch->txns[shown - 1u]->created_utc, .count = shown};
}

static int32_t view_card_first_day(const bank_answered_card *answered, const wallet_tally *tally) {
    if ((answered->dates_given & BANK_DATES_FROM) != 0) return answered->from_day;
    if (tally->count == 0) return answered->to_day;
    return eutime_local_day(bank_lines_clamped_moment(tally->oldest_utc), VIEW_CARD_UTC_OFFSET_S);
}

static void view_card_put_txns_head(rows *builder, const bank_answered_card *answered, const wallet_tally *tally) {
    rows_literal(builder, "Wallet transactions ");
    words_put_date(builder, VIEW_CARD_KEY_DATE, view_card_first_day(answered, tally));
    rows_literal(builder, " to ");
    words_put_date(builder, VIEW_CARD_KEY_DATE, answered->to_day);
    rows_literal(builder, ": ");
    rows_unsigned(builder, VIEW_CARD_KEY_NUMBER, tally->count);
    rows_literal(builder, ".\n");
}

static void view_card_put_found(rows *builder, const view_card_subject *subject, size_t wallet_count) {
    wallet_range range = view_card_txn_range(subject->answered);
    size_t shown = wallet_txns_between(subject->wallet, &range, subject->scratch->txns, VIEW_CARD_TXNS_SHOWN);
    wallet_tally tally = view_card_tally_txns(subject, &range, shown);
    view_card_put_txns_head(builder, subject->answered, &tally);
    for (size_t position = 0; position < shown; position++) {
        const bank_wallet_txn *txn = subject->scratch->txns[position];
        view_card_put_txn(builder, txn, view_card_currency_of(subject, wallet_count, txn->wallet));
    }
    if (tally.count <= shown) return;
    words_put_count(builder, VIEW_CARD_KEY_NUMBER, tally.count - shown, &view_card_older);
    rows_literal(builder, "\n");
}

void view_card_put_txns(rows *builder, const view_card_subject *subject, size_t wallet_count) {
    rows_begin(builder, VIEW_CARD_SHAPE_HEAD);
    if (wallet_txn_count(subject->wallet) == 0) {
        rows_literal(builder, "Wallet transactions: not available yet (Viva has not issued the credentials to read them).\n");
        return;
    }
    view_card_put_found(builder, subject, wallet_count);
}
