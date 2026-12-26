#include <stdbool.h>
#include <stddef.h>

#include "lib/ds/billbook/src/billbook_internal.h"

static billbook_answer second_receipt(billbook *book, uint32_t number) {
    book->sums.second_receipts++;
    if (book->stopped_by == 0) book->stopped_by = number;
    return BILLBOOK_SECOND_RECEIPT;
}

static billbook_answer closed_again(billbook *book, billbook_head *head, const billbook_step *step) {
    if (step->receipt == 0 || step->fiscal_device == 0) return BILLBOOK_SETTLED;
    if (step->receipt == head->receipt && step->fiscal_device == head->fiscal_device) return BILLBOOK_REPEATED;
    if (step->receipt == head->second_receipt) return BILLBOOK_REPEATED;
    head->second_receipt = step->receipt;
    return second_receipt(book, head->number);
}

static bool receipt_taken(const billbook *book, const billbook_step *step) {
    for (uint32_t index = 0; index < BILLBOOK_HEADS && index < book->head_count; index++) {
        const billbook_head *head = &book->heads[index];
        if (head->receipt == step->receipt && head->fiscal_device == step->fiscal_device) return true;
    }
    return false;
}

static bool has_numbers(const billbook_step *step) {
    return step->receipt != 0 && step->fiscal_device != 0;
}

static bool says_nothing_new(const billbook_bill *bill, const billbook_step *step) {
    if (bill->state != BILLBOOK_DISPUTED) return false;
    if (!has_numbers(step) || step->receipt == bill->second_receipt) return true;
    return step->receipt == bill->receipt && step->fiscal_device == bill->fiscal_device;
}

static billbook_answer dispute(billbook *book, billbook_bill *bill, const billbook_step *step) {
    if (says_nothing_new(bill, step)) return BILLBOOK_REPEATED;
    if (bill->state == BILLBOOK_DISPUTED && bill->receipt != 0) {
        bill->second_receipt = step->receipt;
        return second_receipt(book, bill->number);
    }
    bill->version++;
    bill->state = BILLBOOK_DISPUTED;
    bill->receipt = has_numbers(step) ? step->receipt : 0;
    bill->fiscal_device = has_numbers(step) ? step->fiscal_device : 0;
    bill->printed_s = step->printed_s;
    return BILLBOOK_IN_DISPUTE;
}

static billbook_answer print_bill(billbook *book, billbook_bill *bill, const billbook_step *step) {
    billsum_total total = billbook_total(bill);
    if (book->head_count >= BILLBOOK_HEADS) return BILLBOOK_BOOK_FULL;
    book->heads[book->head_count] = (billbook_head){.turnover_cents = total.turnover_cents, .tip_cents = total.tip_cents,
                                                    .printed_s = step->printed_s, .number = bill->number, .paid_by = bill->paid_by,
                                                    .receipt = step->receipt, .fiscal_device = step->fiscal_device,
                                                    .attempt = bill->attempt, .way = bill->way};
    book->head_count++;
    book->sums.printed++;
    billbook_end_bill(book, bill, bill->way);
    return BILLBOOK_DONE;
}

static billbook_answer check_closed(const billbook_bill *bill, const billbook_step *step) {
    int64_t since_s = step->attempt == bill->attempt ? bill->paid_s : bill->opened_s;
    if (step->attempt == 0 || step->attempt > bill->attempt) return BILLBOOK_BAD_ATTEMPT;
    if (step->printed_s == 0) return BILLBOOK_NO_PRINT_TIME;
    return since_s - step->printed_s > BILLBOOK_CLOCK_SLACK_S ? BILLBOOK_PRINTED_BEFORE : BILLBOOK_DONE;
}

static bool is_awaited(const billbook_bill *bill, const billbook_step *step) {
    if (bill->state == BILLBOOK_FILLING || bill->state == BILLBOOK_DISPUTED) return false;
    return step->attempt == bill->attempt && step->cents == bill->due_cents;
}

static billbook_answer keep_time(billbook_bill *bill, const billbook_step *step) {
    if (bill->state == BILLBOOK_NO_NUMBER) return BILLBOOK_REPEATED;
    bill->state = BILLBOOK_NO_NUMBER;
    bill->printed_s = step->printed_s;
    bill->version++;
    return BILLBOOK_DONE;
}

static billbook_answer told_closed(billbook *book, billbook_bill *bill, const billbook_step *step) {
    billbook_answer answer = check_closed(bill, step);
    if (answer != BILLBOOK_DONE) return answer;
    if (!is_awaited(bill, step)) return dispute(book, bill, step);
    if (!has_numbers(step)) return keep_time(bill, step);
    return receipt_taken(book, step) ? dispute(book, bill, step) : print_bill(book, bill, step);
}

static billbook_answer end_attempt(billbook_bill *bill) {
    bool has_print_time = bill->state == BILLBOOK_NO_NUMBER;
    bill->state = has_print_time ? BILLBOOK_DISPUTED : BILLBOOK_FILLING;
    bill->version++;
    return has_print_time ? BILLBOOK_IN_DISPUTE : BILLBOOK_DONE;
}

static billbook_answer told_trouble(billbook_bill *bill, const billbook_step *step) {
    if (step->choice == 0 || step->choice >= BILLBOOK_PROBLEMS) return BILLBOOK_BAD_PROBLEM;
    if (step->attempt == 0 || step->attempt > bill->attempt) return BILLBOOK_BAD_ATTEMPT;
    if (step->attempt < bill->attempt) return BILLBOOK_SETTLED;
    if (bill->state == BILLBOOK_FILLING || bill->state == BILLBOOK_DISPUTED) return BILLBOOK_SETTLED;
    if (step->choice != BILLBOOK_UNKNOWN) return end_attempt(bill);
    if (bill->state != BILLBOOK_CLOSING) return BILLBOOK_SETTLED;
    bill->state = BILLBOOK_NOT_KNOWN;
    bill->version++;
    return BILLBOOK_DONE;
}

static billbook_answer told_booked(billbook *book, billbook_head *head) {
    book->head_count--;
    book->sums.booked++;
    *head = book->heads[book->head_count];
    book->heads[book->head_count] = (billbook_head){0};
    return BILLBOOK_DONE;
}

static billbook_answer told_printed(billbook *book, billbook_head *head, const billbook_step *step) {
    if (step->kind == BILLBOOK_BOOKED) return told_booked(book, head);
    return step->kind == BILLBOOK_CLOSED ? closed_again(book, head, step) : BILLBOOK_SETTLED;
}

billbook_answer billbook_told(billbook *book, const billbook_step *step) {
    const billbook_bill *bill = billbook_find(book, step->bill);
    const billbook_head *head = billbook_printed(book, step->bill);
    if (head != NULL) return told_printed(book, &book->heads[head - book->heads], step);
    if (bill == NULL) return step->bill != 0 && step->bill <= book->last_number ? BILLBOOK_GONE : BILLBOOK_NO_BILL;
    if (step->kind == BILLBOOK_BOOKED) return BILLBOOK_NOT_PRINTED;
    if (step->kind == BILLBOOK_TROUBLE) return told_trouble(&book->bills[bill - book->bills], step);
    return told_closed(book, &book->bills[bill - book->bills], step);
}
