#include <stddef.h>
#include <string.h>

#include "lib/ds/billbook/src/billbook_internal.h"

static uint32_t free_pieces(const billsum_total *total) {
    uint32_t pieces = 0;
    for (uint32_t reason = BILLSUM_SOLD + 1; reason < BILLSUM_REASONS; reason++) pieces += total->pieces[reason];
    return pieces;
}

void billbook_end_bill(billbook *book, billbook_bill *bill, uint8_t way) {
    billsum_total total = billbook_total(bill);
    book->sums.turnover_cents += total.turnover_cents;
    book->sums.discount_cents += total.discount_cents;
    book->sums.paid_cents[way] += total.due_cents;
    book->sums.tip_cents[way] += total.tip_cents;
    for (uint32_t reason = 0; reason < BILLSUM_REASONS; reason++) book->sums.pieces[reason] += total.pieces[reason];
    memset(bill, 0, sizeof *bill);
}

static billbook_answer end_without_payment(billbook *book, billbook_bill *bill, const billsum_total *total) {
    if (total->due_cents != 0) return BILLBOOK_SUM_DIFFERS;
    if (free_pieces(total) == 0) return BILLBOOK_NOTHING_TO_PAY;
    book->sums.without_payment++;
    billbook_end_bill(book, bill, BILLBOOK_NOTHING);
    return BILLBOOK_DONE;
}

static billbook_answer check_till(const billbook *book) {
    if (book->moment == BILLBOOK_UNSET || book->moment >= BILLBOOK_MOMENTS) return BILLBOOK_MOMENT_UNSET;
    if (book->stopped_by != 0) return BILLBOOK_STOPPED;
    return billbook_unclear(book) >= BILLBOOK_UNCLEAR ? BILLBOOK_TWO_UNCLEAR : BILLBOOK_DONE;
}

static billbook_answer check_money(const billbook_bill *bill, const billsum_total *total, const billbook_step *step) {
    int64_t change = 0;
    if (total->turnover_cents == 0) return BILLBOOK_NOTHING_TO_PAY;
    if (step->cents != total->due_cents) return BILLBOOK_SUM_DIFFERS;
    if (step->choice == BILLBOOK_CARD && step->given_cents != 0) return BILLBOOK_BAD_GIVEN;
    if (step->given_cents != 0 && billsum_change(total->due_cents, step->given_cents, &change) != BILLSUM_FINE) return BILLBOOK_BAD_GIVEN;
    return bill->attempt >= BILLBOOK_ATTEMPTS ? BILLBOOK_NO_ATTEMPT_LEFT : BILLBOOK_DONE;
}

static void begin_attempt(billbook_bill *bill, const billbook_step *step) {
    bill->state = BILLBOOK_CLOSING;
    bill->way = step->choice;
    bill->attempt++;
    bill->due_cents = step->cents;
    bill->given_cents = step->given_cents;
    bill->paid_by = step->person;
    bill->paid_s = step->time_s;
    bill->version++;
}

billbook_answer billbook_pay(billbook *book, billbook_bill *bill, const billbook_step *step) {
    billsum_total total = billbook_total(bill);
    billbook_answer answer = BILLBOOK_DONE;
    if (step->choice == 0 || step->choice >= BILLBOOK_WAYS) return BILLBOOK_BAD_WAY;
    if (bill->state != BILLBOOK_FILLING) return BILLBOOK_LOCKED;
    if (step->version != bill->version) return BILLBOOK_VERSION_OLD;
    if (step->choice == BILLBOOK_NOTHING) return end_without_payment(book, bill, &total);
    answer = check_till(book);
    if (answer == BILLBOOK_DONE) answer = check_money(bill, &total, step);
    if (answer == BILLBOOK_DONE) begin_attempt(bill, step);
    return answer;
}
