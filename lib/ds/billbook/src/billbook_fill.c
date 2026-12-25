#include <stdbool.h>
#include <stddef.h>

#include "lib/ds/billbook/src/billbook_internal.h"

static billbook_bill *free_bill(billbook *book) {
    uint32_t live = 0;
    billbook_bill *room = NULL;
    for (uint32_t index = 0; index < BILLBOOK_BILLS; index++) {
        if (book->bills[index].number != 0) live++;
        if (book->bills[index].number == 0 && room == NULL) room = &book->bills[index];
    }
    return book->head_count + live < BILLBOOK_HEADS ? room : NULL;
}

billbook_result billbook_open(billbook *book, const billbook_step *step) {
    billbook_bill *bill = free_bill(book);
    if (bill == NULL || book->last_number >= BILLBOOK_LAST_NUMBER) return (billbook_result){.answer = BILLBOOK_BOOK_FULL};
    book->last_number++;
    bill->number = book->last_number;
    bill->version = 1;
    bill->opened_by = step->person;
    bill->opened_s = step->time_s;
    return (billbook_result){.answer = BILLBOOK_DONE, .bill = bill->number};
}

billbook_answer billbook_add_line(billbook_bill *bill, const billbook_step *step) {
    billsum_total total = billbook_total(bill);
    billsum_answer sum = BILLSUM_FINE;
    if (bill->state != BILLBOOK_FILLING) return BILLBOOK_LOCKED;
    if (bill->lines >= BILLSUM_LINES) return BILLBOOK_BILL_FULL;
    if (step->product == 0) return BILLBOOK_BAD_LINE;
    sum = billsum_add_line(&total, &step->line);
    if (sum == BILLSUM_TOO_MUCH) return BILLBOOK_TOO_MUCH;
    if (sum != BILLSUM_FINE) return BILLBOOK_BAD_LINE;
    bill->line[bill->lines] = (billbook_line){.added_s = step->time_s, .sold = step->line, .product = step->product,
                                              .added_by = step->person};
    bill->lines++;
    bill->version++;
    return BILLBOOK_DONE;
}

static bool needs_reason(const billbook_bill *bill, const billbook_line *line, int64_t now_s) {
    return bill->attempt != 0 || now_s - line->added_s > BILLBOOK_UNDO_S;
}

billbook_answer billbook_take_back(billbook_bill *bill, const billbook_step *step) {
    billbook_line *line = NULL;
    uint32_t taken = 0;
    if (bill->state != BILLBOOK_FILLING) return BILLBOOK_LOCKED;
    if (step->line_index >= bill->lines || step->line_index >= BILLSUM_LINES) return BILLBOOK_NO_LINE;
    line = &bill->line[step->line_index];
    taken = (uint32_t)line->taken + step->pieces;
    if (step->pieces == 0 || taken > line->sold.pieces || taken > UINT16_MAX) return BILLBOOK_BAD_PIECES;
    if (step->choice >= BILLBOOK_WHYS) return BILLBOOK_NEEDS_REASON;
    if (step->choice == BILLBOOK_UNDONE && needs_reason(bill, line, step->time_s)) return BILLBOOK_NEEDS_REASON;
    line->taken = (uint16_t)taken;
    line->taken_s = step->time_s;
    line->taken_by = step->person;
    line->why = step->choice;
    if (bill->attempt != 0) line->unseen = 1;
    bill->version++;
    return BILLBOOK_DONE;
}

billbook_answer billbook_put_tip(billbook_bill *bill, const billbook_step *step) {
    billsum_total total = {0};
    if (bill->state != BILLBOOK_FILLING) return BILLBOOK_LOCKED;
    if (billsum_set_tip(&total, step->cents) != BILLSUM_FINE) return BILLBOOK_BAD_TIP;
    bill->tip_cents = step->cents;
    bill->version++;
    return BILLBOOK_DONE;
}
