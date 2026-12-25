#include "lib/ds/billbook/tests/billbook_kit.h"

#include <stddef.h>
#include <string.h>

enum { NO_STATE = 255, PLAIN_PRICE = 500 };

billbook billbook_kit_book;
int64_t billbook_kit_now_s;
static uint32_t g_press;
static int64_t g_due_cents;

void billbook_kit_begin(void) {
    memset(&billbook_kit_book, 0, sizeof billbook_kit_book);
    billbook_kit_book.moment = BILLBOOK_AT_PAYMENT;
    billbook_kit_now_s = BILLBOOK_KIT_START_S;
    g_press = 0;
    g_due_cents = 0;
}

billbook_step billbook_kit_step(billbook_kind kind, uint32_t bill) {
    g_press++;
    return (billbook_step){.time_s = billbook_kit_now_s, .device = 1, .press = g_press, .person = BILLBOOK_KIT_SELLER, .bill = bill,
                           .kind = (uint8_t)kind};
}

billbook_answer billbook_kit_apply(const billbook_step *step) {
    return billbook_apply(&billbook_kit_book, step).answer;
}

uint32_t billbook_kit_open(void) {
    billbook_step step = billbook_kit_step(BILLBOOK_OPEN, 0);
    return billbook_apply(&billbook_kit_book, &step).bill;
}

billbook_answer billbook_kit_sell(uint32_t bill, int32_t price_cents, uint16_t pieces) {
    billbook_step step = billbook_kit_step(BILLBOOK_LINE, bill);
    step.product = 11;
    step.line = (billsum_line){.price_cents = price_cents, .pieces = pieces};
    return billbook_kit_apply(&step);
}

billbook_answer billbook_kit_give(uint32_t bill, uint8_t reason) {
    billbook_step step = billbook_kit_step(BILLBOOK_LINE, bill);
    step.product = 12;
    step.line = (billsum_line){.pieces = 1, .reason = reason};
    return billbook_kit_apply(&step);
}

billbook_step billbook_kit_payment(uint32_t bill, billbook_way way) {
    const billbook_bill *found = billbook_find(&billbook_kit_book, bill);
    billbook_step step = billbook_kit_step(BILLBOOK_PAY, bill);
    step.choice = (uint8_t)way;
    if (found == NULL) return step;
    step.version = found->version;
    step.cents = billbook_total(found).due_cents;
    return step;
}

billbook_answer billbook_kit_pay(uint32_t bill, billbook_way way) {
    billbook_step step = billbook_kit_payment(bill, way);
    g_due_cents = step.cents;
    return billbook_kit_apply(&step);
}

billbook_step billbook_kit_receipt(uint32_t bill, uint16_t attempt, uint32_t receipt) {
    return (billbook_step){.time_s = billbook_kit_now_s, .cents = g_due_cents, .printed_s = billbook_kit_now_s, .bill = bill,
                           .receipt = receipt, .fiscal_device = receipt == 0 ? 0 : BILLBOOK_KIT_FISCAL, .attempt = attempt,
                           .kind = BILLBOOK_CLOSED};
}

billbook_answer billbook_kit_close(uint32_t bill, uint32_t receipt) {
    billbook_step step = billbook_kit_receipt(bill, 1, receipt);
    return billbook_kit_apply(&step);
}

billbook_answer billbook_kit_trouble(uint32_t bill, uint16_t attempt, uint8_t problem) {
    billbook_step step = {.time_s = billbook_kit_now_s, .bill = bill, .attempt = attempt, .kind = BILLBOOK_TROUBLE, .choice = problem};
    return billbook_kit_apply(&step);
}

uint8_t billbook_kit_state(uint32_t bill) {
    const billbook_bill *found = billbook_find(&billbook_kit_book, bill);
    return found == NULL ? NO_STATE : found->state;
}

uint32_t billbook_kit_paying(void) {
    uint32_t bill = billbook_kit_open();
    if (billbook_kit_sell(bill, PLAIN_PRICE, 1) != BILLBOOK_DONE) return 0;
    return billbook_kit_pay(bill, BILLBOOK_CARD) == BILLBOOK_DONE ? bill : 0;
}
