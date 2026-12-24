#include "lib/ds/faultbook/tests/faultbook_kit.h"

#include <stdbool.h>
#include <string.h>

static faultbook g_kit_before;

uint32_t faultbook_kit_try(faultbook *book, const faultbook_fact *fact) {
    faultbook_rc rc;
    bool taken;
    memcpy(&g_kit_before, book, sizeof g_kit_before);
    rc = faultbook_apply(book, fact);
    taken = rc == FAULTBOOK_YES || rc == FAULTBOOK_ASKS_FOR_A_SWEEP;
    if (!taken && memcmp(&g_kit_before, book, sizeof g_kit_before) != 0) return FAULTBOOK_KIT_BYTES_CHANGED;
    return rc;
}

faultbook_fact faultbook_kit_opening(uint64_t fault, uint64_t earlier) {
    faultbook_fact fact = {.what = FAULTBOOK_OPENED, .fault = fault, .earlier = earlier, .day = FAULTBOOK_KIT_TODAY};
    fact.writer = FAULTBOOK_KIT_WRITERS + fault;
    fact.seen = FAULTBOOK_SEEN_IN_PRODUCTION;
    fact.tree[0] = 1;
    return fact;
}

uint32_t faultbook_kit_open(faultbook *book, uint64_t fault, uint64_t earlier) {
    faultbook_fact fact = faultbook_kit_opening(fault, earlier);
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_kind(faultbook *book, uint64_t fault, uint64_t kind) {
    faultbook_fact fact = {.what = FAULTBOOK_KIND_NAMED, .fault = fault, .kind = kind};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_choose(faultbook *book, uint64_t fault, faultbook_answer answer, uint64_t check) {
    faultbook_fact fact = {.what = FAULTBOOK_ANSWER_CHOSEN, .fault = fault, .answer = answer, .check = check};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_prove(faultbook *book, uint64_t fault, uint64_t check) {
    faultbook_fact fact = {.what = FAULTBOOK_PROVEN, .fault = fault, .check = check, .day = FAULTBOOK_KIT_TODAY};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_excuse(faultbook *book, uint64_t fault, uint64_t yes, uint32_t until_day) {
    faultbook_fact fact = {.what = FAULTBOOK_EXCUSED, .fault = fault, .yes = yes, .until_day = until_day};
    fact.day = FAULTBOOK_KIT_TODAY;
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_close(faultbook *book, uint64_t fault, uint32_t day) {
    faultbook_fact fact = {.what = FAULTBOOK_ASKED_TO_CLOSE, .fault = fault, .day = day};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_again(faultbook *book, uint64_t fault, uint32_t day) {
    faultbook_fact fact = {.what = FAULTBOOK_OPENED_AGAIN, .fault = fault, .day = day};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_swept(faultbook *book, uint64_t kind) {
    faultbook_fact fact = {.what = FAULTBOOK_SWEEP_FINISHED, .kind = kind};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_repair(faultbook *book, uint64_t fault, uint64_t kind, uint64_t check) {
    faultbook_kit_open(book, fault, 0);
    faultbook_kit_kind(book, fault, kind);
    return faultbook_kit_choose(book, fault, FAULTBOOK_NEW_CHECK, check);
}

uint32_t faultbook_kit_guard(faultbook *book, uint64_t fault, uint64_t kind, uint64_t check) {
    faultbook_kit_repair(book, fault, kind, check);
    faultbook_kit_prove(book, fault, check);
    return faultbook_kit_close(book, fault, FAULTBOOK_KIT_TODAY);
}
