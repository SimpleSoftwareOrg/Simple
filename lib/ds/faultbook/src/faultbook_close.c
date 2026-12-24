#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/src/faultbook_internal.h"

static bool has_ended(const faultbook_fault *fault, uint32_t day) {
    return fault->how == FAULTBOOK_BY_EXCEPTION && day >= fault->until_day;
}

bool faultbook_is_open(const faultbook_fault *fault, uint32_t day) {
    return fault->how == FAULTBOOK_STANDS_OPEN || has_ended(fault, day);
}

const faultbook_fault *faultbook_ended(const faultbook *book, uint32_t day) {
    for (uint32_t index = 0; index < book->count; index++) {
        if (has_ended(&book->faults[index], day)) return &book->faults[index];
    }
    return NULL;
}

faultbook_rc faultbook_may_close(const faultbook *book, uint64_t fault, uint32_t day) {
    const faultbook_fault *row = faultbook_find(book, fault);
    if (row == NULL) return FAULTBOOK_NO_SUCH_FAULT;
    if (!faultbook_is_open(row, day)) return FAULTBOOK_ALREADY_CLOSED;
    if (row->control == FAULTBOOK_CONTROL_PROVEN) return FAULTBOOK_YES;
    if (row->yes != 0) return day < row->until_day ? FAULTBOOK_YES : FAULTBOOK_ENDED;
    return row->control == FAULTBOOK_CONTROL_NOT_ENOUGH ? FAULTBOOK_NOT_ENOUGH : FAULTBOOK_NOT_PROVEN;
}

void faultbook_end(faultbook *book, faultbook_fault *row, faultbook_how how, uint32_t day) {
    if (how == FAULTBOOK_BY_CONTROL) book->held--;
    book->closings++;
    row->closing = book->closings;
    row->closed_day = day;
    row->how = how;
}

faultbook_rc faultbook_close(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    faultbook_rc rc = faultbook_may_close(book, fact->fault, fact->day);
    if (rc != FAULTBOOK_YES) return rc;
    faultbook_end(book, row, row->control == FAULTBOOK_CONTROL_PROVEN ? FAULTBOOK_BY_CONTROL : FAULTBOOK_BY_EXCEPTION, fact->day);
    return FAULTBOOK_YES;
}

faultbook_rc faultbook_open_again(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    if (row == NULL) return FAULTBOOK_NO_SUCH_FAULT;
    if (row->how == FAULTBOOK_STANDS_OPEN) return FAULTBOOK_STILL_OPEN;
    if (!has_ended(row, fact->day)) return FAULTBOOK_ALREADY_CLOSED;
    row->how = FAULTBOOK_STANDS_OPEN;
    row->closing = 0;
    row->closed_day = 0;
    return FAULTBOOK_YES;
}
