#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/src/faultbook_internal.h"

bool faultbook_is_over(const faultbook_fault *row) {
    return row->how == FAULTBOOK_BY_CONTROL || row->how == FAULTBOOK_AS_DOUBLE || row->how == FAULTBOOK_AS_NONE;
}

static bool holds_no_more(const faultbook_fault *row, uint64_t now_us) {
    if (row->how == FAULTBOOK_BY_EXCEPTION) return now_us >= row->until_us;
    return row->how == FAULTBOOK_CONTROL_TAKEN_OUT;
}

bool faultbook_is_open(const faultbook_fault *fault, uint64_t now_us) {
    return fault->how == FAULTBOOK_STANDS_OPEN || holds_no_more(fault, now_us);
}

static bool stands_guard(const faultbook_fault *row) {
    bool made_here = faultbook_same_item(row->made_in, row->item);
    bool landed = made_here ? row->landing == FAULTBOOK_LANDED : faultbook_same_item(row->made_in, row->guard_in);
    return row->control == FAULTBOOK_CONTROL_PROVEN && landed;
}

static faultbook_rc missing_in(const faultbook_fault *row) {
    if (row->control == FAULTBOOK_CONTROL_PROVEN) return FAULTBOOK_NOT_LANDED;
    if (row->yes != 0) return FAULTBOOK_ENDED;
    return row->control == FAULTBOOK_CONTROL_NOT_ENOUGH ? FAULTBOOK_NOT_ENOUGH : FAULTBOOK_NOT_PROVEN;
}

static faultbook_rc judge(const faultbook_fault *row, uint64_t now_us) {
    bool excused = now_us < row->until_us;
    if (faultbook_is_over(row)) return FAULTBOOK_ALREADY_CLOSED;
    if (!stands_guard(row)) {
        if (!faultbook_is_open(row, now_us)) return FAULTBOOK_ALREADY_CLOSED;
        if (!excused) return missing_in(row);
    }
    return row->turn == FAULTBOOK_ITEM_AT_WORK ? FAULTBOOK_NOBODY_WAITS : FAULTBOOK_YES;
}

faultbook_rc faultbook_may_close(const faultbook *book, uint64_t fault, uint64_t now_us) {
    const faultbook_fault *row = faultbook_find(book, fault);
    return row == NULL ? FAULTBOOK_NO_SUCH_FAULT : judge(row, now_us);
}

const faultbook_fault *faultbook_next_to_open(const faultbook *book, uint64_t now_us) {
    for (uint32_t index = 0; index < book->count; index++) {
        if (holds_no_more(&book->faults[index], now_us)) return &book->faults[index];
    }
    return NULL;
}

const faultbook_fault *faultbook_next_to_close(const faultbook *book, uint64_t now_us) {
    for (uint32_t index = 0; index < book->count; index++) {
        if (judge(&book->faults[index], now_us) == FAULTBOOK_YES) return &book->faults[index];
    }
    return NULL;
}

static void end(faultbook *book, faultbook_fault *row, faultbook_how how, uint64_t now_us) {
    row->how = how;
    if (faultbook_is_over(row)) book->held--;
    book->closings++;
    row->closing = book->closings;
    row->closed_us = now_us;
}

faultbook_rc faultbook_close(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    faultbook_rc rc = faultbook_may_close(book, fact->fault, fact->now_us);
    if (rc != FAULTBOOK_YES) return rc;
    end(book, row, stands_guard(row) ? FAULTBOOK_BY_CONTROL : FAULTBOOK_BY_EXCEPTION, fact->now_us);
    return FAULTBOOK_YES;
}

faultbook_rc faultbook_double(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    const faultbook_fault *other = faultbook_follow(book, fact->other);
    faultbook_rc rc = faultbook_must_be_held(row);
    if (rc != FAULTBOOK_YES) return rc;
    if (other == NULL || other == row) return FAULTBOOK_NO_OTHER_FAULT;
    row->other = other->fault;
    faultbook_leave_kind(book, row);
    end(book, row, FAULTBOOK_AS_DOUBLE, fact->now_us);
    return FAULTBOOK_YES;
}

faultbook_rc faultbook_none(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    faultbook_rc rc = faultbook_must_be_held(row);
    if (rc != FAULTBOOK_YES) return rc;
    if (fact->yes == 0) return FAULTBOOK_NO_YES;
    row->yes = fact->yes;
    faultbook_leave_kind(book, row);
    end(book, row, FAULTBOOK_AS_NONE, fact->now_us);
    return FAULTBOOK_YES;
}

faultbook_rc faultbook_open_again(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    if (row == NULL) return FAULTBOOK_NO_SUCH_FAULT;
    if (row->how == FAULTBOOK_STANDS_OPEN) return FAULTBOOK_STILL_OPEN;
    if (!holds_no_more(row, fact->now_us)) return FAULTBOOK_ALREADY_CLOSED;
    row->how = FAULTBOOK_STANDS_OPEN;
    row->closing = 0;
    row->closed_us = 0;
    return FAULTBOOK_YES;
}
