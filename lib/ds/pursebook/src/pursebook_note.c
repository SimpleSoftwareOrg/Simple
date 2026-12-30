#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/units.h"
#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/src/pursebook_internal.h"

static const uint64_t day_us = (uint64_t)CORE_MICROS_PER_SECOND * PURSEBOOK_DAY_S;

static pursebook_rc bill_fits(const pursebook *book, const pursebook_bill *bill) {
    if (bill->number == 0) return PURSEBOOK_INCOMPLETE;
    if (pursebook_slot(book, bill->purse) == PURSEBOOK_NONE) return PURSEBOOK_NO_SUCH_PURSE;
    for (uint32_t row = 0; row < PURSEBOOK_BILL_ROWS; row++) {
        if (book->bills[row].number == bill->number && book->bills[row].purse == bill->purse) return PURSEBOOK_REPEATED;
    }
    return bill->number <= book->bills_from ? PURSEBOOK_BILL_TOO_OLD : PURSEBOOK_APPLIED;
}

static void remember(pursebook *book, const pursebook_bill *bill) {
    pursebook_paid *lowest = &book->bills[0];
    for (uint32_t row = 1; row < PURSEBOOK_BILL_ROWS; row++) {
        if (book->bills[row].number < lowest->number) lowest = &book->bills[row];
    }
    if (bill->number < lowest->number) {
        book->bills_from = bill->number;
        return;
    }
    if (lowest->number != 0) book->bills_from = lowest->number;
    *lowest = (pursebook_paid){.purse = bill->purse, .number = bill->number};
}

static bool is_for_an_earlier_month(const pursebook *book, const pursebook_bill *bill) {
    return bill->until_us != 0 && (bill->until_us - 1u) / day_us < (uint64_t)book->month;
}

static void count_bill(pursebook *book, uint64_t purse, const pursebook_bill *bill) {
    uint32_t slot = pursebook_slot(book, purse);
    if (slot == PURSEBOOK_NONE) return;
    if (book->purses[slot].period == PURSEBOOK_MONTH && is_for_an_earlier_month(book, bill)) return;
    book->purses[slot].used = pursebook_plus(book->purses[slot].used, bill->amount);
}

pursebook_rc pursebook_note(pursebook *book, const pursebook_bill *bill) {
    pursebook_rc fits = bill_fits(book, bill);
    bool open;
    if (fits != PURSEBOOK_APPLIED) return fits;
    pursebook_turn(book, bill->time_s);
    open = pursebook_is_open(book, bill->purse);
    remember(book, bill);
    count_bill(book, bill->purse, bill);
    count_bill(book, pursebook_parent_of(book, bill->purse), bill);
    return open && !pursebook_is_open(book, bill->purse) ? PURSEBOOK_APPLIED_AND_CLOSED : PURSEBOOK_APPLIED;
}
