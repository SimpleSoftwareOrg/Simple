#include <stdbool.h>
#include <stddef.h>

#include "lib/ds/billbook/src/billbook_internal.h"

static const int64_t last_second = 253402300799;

static bool is_time(int64_t second) {
    return second >= 0 && second <= last_second;
}

static billbook_answer press_bill(billbook *book, billbook_bill *bill, const billbook_step *step) {
    if (step->kind == BILLBOOK_LINE) return billbook_add_line(bill, step);
    if (step->kind == BILLBOOK_TAKE_BACK) return billbook_take_back(bill, step);
    if (step->kind == BILLBOOK_TIP) return billbook_put_tip(bill, step);
    return billbook_pay(book, bill, step);
}

static billbook_result press_on(billbook *book, const billbook_step *step) {
    const billbook_bill *bill = billbook_find(book, step->bill);
    billbook_result result = {.answer = BILLBOOK_NO_BILL, .bill = step->bill, .line_index = step->line_index};
    if (bill == NULL) {
        if (step->bill != 0 && step->bill <= book->last_number) result.answer = BILLBOOK_GONE;
        return result;
    }
    if (step->kind == BILLBOOK_LINE) result.line_index = bill->lines;
    result.answer = press_bill(book, &book->bills[bill - book->bills], step);
    return result;
}

billbook_result billbook_apply(billbook *book, const billbook_step *step) {
    billbook_result result = {.answer = BILLBOOK_BAD_KIND, .bill = step->bill};
    if (step->kind == 0 || step->kind >= BILLBOOK_KINDS) return result;
    if (!is_time(step->time_s) || !is_time(step->printed_s)) {
        result.answer = BILLBOOK_BAD_TIME;
        return result;
    }
    if (step->kind >= BILLBOOK_CLOSED) {
        result.answer = billbook_told(book, step);
        return result;
    }
    result.answer = billbook_count_press(book, step);
    if (result.answer != BILLBOOK_DONE) return result;
    return step->kind == BILLBOOK_OPEN ? billbook_open(book, step) : press_on(book, step);
}
