#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/src/faultbook_internal.h"

typedef faultbook_rc (*fact_rule)(faultbook *book, const faultbook_fact *fact);

static const fact_rule rules[] = {
    [FAULTBOOK_OPENED] = faultbook_enter,
    [FAULTBOOK_KIND_NAMED] = faultbook_name_kind,
    [FAULTBOOK_ANSWER_CHOSEN] = faultbook_choose,
    [FAULTBOOK_PROVEN] = faultbook_prove,
    [FAULTBOOK_EXCUSED] = faultbook_excuse,
    [FAULTBOOK_ASKED_TO_CLOSE] = faultbook_close,
    [FAULTBOOK_OPENED_AGAIN] = faultbook_open_again,
    [FAULTBOOK_ITEM_WAITS] = faultbook_wait,
    [FAULTBOOK_ITEM_GOES_TO_LANDING] = faultbook_go,
    [FAULTBOOK_WORK_ENDED] = faultbook_end_work,
    [FAULTBOOK_WORK_WENT_BACK] = faultbook_go_back,
    [FAULTBOOK_IS_A_DOUBLE] = faultbook_double,
    [FAULTBOOK_WAS_NONE] = faultbook_none,
    [FAULTBOOK_SWEEP_ASKED] = faultbook_ask_sweep,
    [FAULTBOOK_SWEEP_FINISHED] = faultbook_end_sweep,
    [FAULTBOOK_SWEEP_NOT_TAKEN] = faultbook_end_sweep,
};

faultbook_rc faultbook_apply(faultbook *book, const faultbook_fact *fact) {
    uint32_t what = (uint32_t)fact->what;
    if (what == FAULTBOOK_NO_FACT || what >= sizeof rules / sizeof rules[0]) return FAULTBOOK_UNKNOWN_FACT;
    return rules[what](book, fact);
}

static uint32_t index_of(const faultbook *book, uint64_t fault) {
    uint32_t index = 0;
    while (index < book->count && book->faults[index].fault != fault) index++;
    return index;
}

const faultbook_fault *faultbook_find(const faultbook *book, uint64_t fault) {
    uint32_t index = index_of(book, fault);
    return index == book->count ? NULL : &book->faults[index];
}

faultbook_fault *faultbook_row(faultbook *book, uint64_t fault) {
    uint32_t index = index_of(book, fault);
    return index == book->count ? NULL : &book->faults[index];
}

bool faultbook_same_item(faultbook_item left, faultbook_item right) {
    return left.seq == right.seq && left.cluster == right.cluster && left.epoch == right.epoch;
}

const faultbook_fault *faultbook_find_item(const faultbook *book, faultbook_item item) {
    for (uint32_t index = 0; index < book->count; index++) {
        if (faultbook_same_item(book->faults[index].item, item)) return &book->faults[index];
    }
    return NULL;
}

const faultbook_fault *faultbook_follow(const faultbook *book, uint64_t fault) {
    const faultbook_fault *row = faultbook_find(book, fault);
    while (row != NULL && row->how == FAULTBOOK_AS_DOUBLE) row = faultbook_find(book, row->other);
    return row;
}
