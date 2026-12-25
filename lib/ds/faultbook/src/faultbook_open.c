#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/src/faultbook_internal.h"

static bool is_complete(const faultbook_fact *fact) {
    bool named = fact->fault != 0 && fact->fault != fact->earlier;
    return named && fact->item.seq != 0 && fact->project != 0 && fact->seen <= FAULTBOOK_SEEN_BY_TEST_RUN;
}

static void mark_control(faultbook *book, const faultbook_fault *failed) {
    uint64_t kind = failed->kind;
    uint64_t check = failed->check;
    uint64_t fault = failed->fault;
    for (uint32_t index = 0; index < book->count; index++) {
        faultbook_fault *row = &book->faults[index];
        bool same = check != 0 && row->check == check && row->kind == kind;
        if (!same && row->fault != fault) continue;
        if (row->how == FAULTBOOK_BY_CONTROL) row->control = FAULTBOOK_CONTROL_NOT_ENOUGH;
        if (!faultbook_is_over(row)) faultbook_drop_answer(row, FAULTBOOK_CONTROL_NOT_ENOUGH);
    }
}

static uint64_t turn_to_go(const faultbook_fault *row, uint64_t earlier) {
    return faultbook_is_over(row) && row->fault != earlier ? row->closing : UINT64_MAX;
}

static faultbook_fault *place_for(faultbook *book, uint64_t earlier) {
    faultbook_fault *place = &book->faults[0];
    if (book->count < FAULTBOOK_ROWS) {
        book->count++;
        return &book->faults[book->count - 1u];
    }
    for (uint32_t index = 1; index < FAULTBOOK_ROWS; index++) {
        if (turn_to_go(&book->faults[index], earlier) < turn_to_go(place, earlier)) place = &book->faults[index];
    }
    faultbook_leave_book(book, place);
    return place;
}

faultbook_rc faultbook_enter(faultbook *book, const faultbook_fact *fact) {
    const faultbook_fault *earlier = faultbook_follow(book, fact->earlier);
    uint64_t known = earlier == NULL ? fact->earlier : earlier->fault;
    faultbook_fault *row;
    if (!is_complete(fact)) return FAULTBOOK_INCOMPLETE;
    if (faultbook_find(book, fact->fault) != NULL || faultbook_find_item(book, fact->item) != NULL) return FAULTBOOK_FAULT_KNOWN;
    if (book->held >= FAULTBOOK_OPEN_MOST) return FAULTBOOK_FULL;
    if (earlier != NULL && earlier->how == FAULTBOOK_BY_CONTROL) mark_control(book, earlier);
    row = place_for(book, known);
    *row = (faultbook_fault){.fault = fact->fault, .earlier = known, .item = fact->item, .project = fact->project};
    row->writer = fact->writer;
    row->seen = fact->seen;
    memcpy(row->tree, fact->tree, sizeof row->tree);
    book->held++;
    return FAULTBOOK_YES;
}
