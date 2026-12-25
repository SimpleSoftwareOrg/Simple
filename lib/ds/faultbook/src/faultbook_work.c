#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/src/faultbook_internal.h"

static faultbook_fault *row_of(faultbook *book, faultbook_item item) {
    const faultbook_fault *known = faultbook_find_item(book, item);
    return known == NULL ? NULL : faultbook_row(book, known->fault);
}

static void drop_what_never_landed(faultbook_fault *row) {
    bool made_here = faultbook_same_item(row->made_in, row->item);
    if (made_here && row->landing != FAULTBOOK_LANDED && !faultbook_is_over(row)) faultbook_drop_answer(row, FAULTBOOK_CONTROL_NOT_PROVEN);
}

faultbook_rc faultbook_wait(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = row_of(book, fact->item);
    if (row == NULL) return FAULTBOOK_UNKNOWN_WORK;
    row->turn = FAULTBOOK_ITEM_WAITING;
    if (row->landing == FAULTBOOK_ON_ITS_WAY) row->landing = FAULTBOOK_LANDED;
    drop_what_never_landed(row);
    return FAULTBOOK_YES;
}

faultbook_rc faultbook_go(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = row_of(book, fact->item);
    if (row == NULL) return FAULTBOOK_UNKNOWN_WORK;
    if (row->landing == FAULTBOOK_NOT_ON_ITS_WAY) row->landing = FAULTBOOK_ON_ITS_WAY;
    return FAULTBOOK_YES;
}

static bool has_landed(const faultbook *book, const faultbook_fact *fact) {
    const faultbook_fault *own = faultbook_find_item(book, fact->item);
    if (!fact->done) return false;
    if (fact->work == FAULTBOOK_WORK_MAY_LAND) return own != NULL && own->landing == FAULTBOOK_LANDED;
    return fact->work == FAULTBOOK_WORK_ALWAYS_LANDS;
}

static bool is_the_wished_guard(const faultbook_fault *row, const faultbook_fact *fact) {
    return row->fault == fact->fault && (row->made_in.seq == 0 || faultbook_same_item(row->made_in, row->item));
}

static bool settle(faultbook_fault *row, const faultbook_fact *fact, bool landed) {
    bool made_there = faultbook_same_item(row->made_in, fact->item);
    bool concerns = made_there || is_the_wished_guard(row, fact);
    if (faultbook_same_item(row->item, fact->item)) {
        row->turn = FAULTBOOK_ITEM_ENDED;
        drop_what_never_landed(row);
        return true;
    }
    if (concerns && landed) row->guard_in = fact->item;
    if (made_there && !landed && !faultbook_is_over(row)) faultbook_drop_answer(row, FAULTBOOK_CONTROL_NOT_PROVEN);
    return concerns;
}

faultbook_rc faultbook_end_work(faultbook *book, const faultbook_fact *fact) {
    bool landed = has_landed(book, fact);
    bool known = false;
    if (fact->item.seq == 0) return FAULTBOOK_INCOMPLETE;
    for (uint32_t index = 0; index < book->count; index++) {
        if (settle(&book->faults[index], fact, landed)) known = true;
    }
    return known ? FAULTBOOK_YES : FAULTBOOK_UNKNOWN_WORK;
}

static bool forget_landing(faultbook_fault *row, faultbook_item item) {
    bool guarded = faultbook_same_item(row->guard_in, item);
    if (guarded) row->guard_in = (faultbook_item){0};
    if (!faultbook_same_item(row->item, item)) return guarded;
    row->landing = FAULTBOOK_NOT_ON_ITS_WAY;
    if (row->turn == FAULTBOOK_ITEM_WAITING) row->turn = FAULTBOOK_ITEM_AT_WORK;
    return true;
}

static bool take_back(faultbook *book, faultbook_fault *row, faultbook_item item) {
    bool concerns = faultbook_same_item(row->item, item) || faultbook_same_item(row->made_in, item);
    bool landed = forget_landing(row, item);
    if (!concerns) return landed;
    if (row->how == FAULTBOOK_BY_CONTROL) {
        row->how = FAULTBOOK_CONTROL_TAKEN_OUT;
        book->held++;
    }
    faultbook_drop_answer(row, FAULTBOOK_CONTROL_NOT_PROVEN);
    return true;
}

faultbook_rc faultbook_go_back(faultbook *book, const faultbook_fact *fact) {
    bool known = false;
    if (fact->item.seq == 0) return FAULTBOOK_INCOMPLETE;
    for (uint32_t index = 0; index < book->count; index++) {
        if (take_back(book, &book->faults[index], fact->item)) known = true;
    }
    return known ? FAULTBOOK_YES : FAULTBOOK_UNKNOWN_WORK;
}
