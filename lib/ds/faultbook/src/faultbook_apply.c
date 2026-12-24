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
    [FAULTBOOK_SWEEP_FINISHED] = faultbook_finish_sweep,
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
