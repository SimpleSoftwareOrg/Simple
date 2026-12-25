#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/billbook/billbook.h"

enum { MOST_STEPS = 200, KNOWN_KINDS = 10, FEW = 4 };

static billbook g_book;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void tame(billbook_step *step) {
    step->kind %= KNOWN_KINDS;
    step->bill %= FEW;
    step->attempt %= FEW;
    step->device %= FEW;
    step->line_index %= FEW;
    if ((step->product & 1u) != 0) return;
    step->line.price_cents &= 1023;
    step->line.pieces %= FEW;
    step->line.percent_off = 0;
    step->line.reason %= FEW;
}

static void aim(billbook_step *step) {
    const billbook_bill *bill = billbook_find(&g_book, step->bill);
    if (bill == NULL || (step->person & 1u) != 0) return;
    step->version = bill->version;
    step->cents = step->kind == BILLBOOK_TIP ? step->cents & 1023 : billbook_total(bill).due_cents;
    step->given_cents = 0;
    step->printed_s = bill->paid_s + 1;
}

static void check_book(void) {
    const billbook_sums *sums = &g_book.sums;
    int64_t tips = sums->tip_cents[BILLBOOK_CARD] + sums->tip_cents[BILLBOOK_CASH];
    int64_t paid = sums->paid_cents[BILLBOOK_CARD] + sums->paid_cents[BILLBOOK_CASH];
    require(paid == sums->turnover_cents + tips);
    require(sums->paid_cents[BILLBOOK_NOTHING] == 0);
    require(sums->printed == sums->booked + g_book.head_count);
    require(sums->turnover_cents >= 0 && tips >= 0 && sums->discount_cents >= 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_book, 0, sizeof g_book);
    if (size == 0) return 0;
    g_book.moment = data[0] % FEW;
    data++;
    size--;
    for (uint32_t count = 0; count < MOST_STEPS && size >= sizeof(billbook_step); count++) {
        billbook_step step;
        memcpy(&step, data, sizeof step);
        tame(&step);
        aim(&step);
        require(billbook_apply(&g_book, &step).answer < BILLBOOK_ANSWERS);
        check_book();
        data += sizeof step;
        size -= sizeof step;
    }
    return 0;
}
