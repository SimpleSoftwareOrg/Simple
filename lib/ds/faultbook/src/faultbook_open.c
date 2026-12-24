#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/src/faultbook_internal.h"

static bool is_complete(const faultbook_fact *fact) {
    bool seen = fact->seen != FAULTBOOK_SEEN_NOWHERE && fact->seen <= FAULTBOOK_SEEN_ON_RED_MAIN;
    return seen && fact->fault != 0 && fact->fault != fact->earlier;
}

static void mark_control(faultbook *book, const faultbook_fault *failed) {
    uint64_t kind = failed->kind;
    uint64_t check = failed->check;
    uint64_t fault = failed->fault;
    for (uint32_t index = 0; index < book->count; index++) {
        faultbook_fault *row = &book->faults[index];
        bool same = check != 0 && row->check == check && row->kind == kind;
        if (row->control == FAULTBOOK_CONTROL_PROVEN && (same || row->fault == fault)) row->control = FAULTBOOK_CONTROL_NOT_ENOUGH;
    }
}

static uint64_t turn_to_go(const faultbook_fault *row, uint64_t earlier) {
    return row->how == FAULTBOOK_BY_CONTROL && row->fault != earlier ? row->closing : UINT64_MAX;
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
    return place;
}

faultbook_rc faultbook_enter(faultbook *book, const faultbook_fact *fact) {
    const faultbook_fault *earlier = faultbook_find(book, fact->earlier);
    faultbook_fault *row;
    if (!is_complete(fact)) return FAULTBOOK_INCOMPLETE;
    if (faultbook_find(book, fact->fault) != NULL) return FAULTBOOK_FAULT_KNOWN;
    if (earlier != NULL && faultbook_is_open(earlier, fact->day)) return FAULTBOOK_EARLIER_IS_OPEN;
    if (book->held == FAULTBOOK_OPEN_MOST) return FAULTBOOK_FULL;
    if (earlier != NULL && earlier->how == FAULTBOOK_BY_CONTROL) mark_control(book, earlier);
    row = place_for(book, fact->earlier);
    *row = (faultbook_fault){.fault = fact->fault, .earlier = fact->earlier, .writer = fact->writer, .seen = fact->seen};
    memcpy(row->tree, fact->tree, sizeof row->tree);
    book->held++;
    return FAULTBOOK_YES;
}
