#include "lib/ds/faultbook/tests/faultbook_kit.h"

#include <stdbool.h>
#include <string.h>

static faultbook g_kit_before;

static bool is_taken(uint32_t rc) {
    return rc == FAULTBOOK_YES || rc == FAULTBOOK_ASKS_FOR_A_SWEEP;
}

uint32_t faultbook_kit_try(faultbook *book, const faultbook_fact *fact) {
    faultbook_rc rc;
    bool taken;
    memcpy(&g_kit_before, book, sizeof g_kit_before);
    rc = faultbook_apply(book, fact);
    taken = is_taken(rc);
    if (!taken && memcmp(&g_kit_before, book, sizeof g_kit_before) != 0) return FAULTBOOK_KIT_BYTES_CHANGED;
    return rc;
}

faultbook_item faultbook_kit_item(uint64_t seq) {
    return (faultbook_item){.seq = seq, .cluster = 1, .epoch = 1};
}

faultbook_fact faultbook_kit_opening(uint64_t fault, uint64_t earlier) {
    faultbook_fact fact = {.what = FAULTBOOK_OPENED, .fault = fault, .earlier = earlier, .item = faultbook_kit_item(fault)};
    fact.project = FAULTBOOK_KIT_PROJECT;
    fact.writer = FAULTBOOK_KIT_WRITERS + fault;
    fact.seen = FAULTBOOK_SEEN_IN_PRODUCTION;
    fact.tree[0] = 1;
    return fact;
}

faultbook_fact faultbook_kit_answer(uint64_t fault, uint64_t check, uint64_t made_in) {
    faultbook_fact fact = {.what = FAULTBOOK_ANSWER_CHOSEN, .fault = fault, .answer = FAULTBOOK_NEW_CHECK, .check = check};
    fact.answered = FAULTBOOK_KIT_ANSWERS + fault;
    fact.item = faultbook_kit_item(made_in);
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
    faultbook_fact fact = faultbook_kit_answer(fault, check, fault);
    fact.answer = answer;
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_choose_in(faultbook *book, uint64_t fault, uint64_t check, uint64_t made_in) {
    faultbook_fact fact = faultbook_kit_answer(fault, check, made_in);
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_prove(faultbook *book, uint64_t fault, uint64_t check) {
    faultbook_fact fact = {.what = FAULTBOOK_PROVEN, .fault = fault, .check = check, .answered = FAULTBOOK_KIT_ANSWERS + fault};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_excuse(faultbook *book, uint64_t fault, uint64_t yes, uint64_t until_us) {
    faultbook_fact fact = {.what = FAULTBOOK_EXCUSED, .fault = fault, .yes = yes, .until_us = until_us};
    fact.now_us = FAULTBOOK_KIT_NOW;
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_close(faultbook *book, uint64_t fault, uint64_t now_us) {
    faultbook_fact fact = {.what = FAULTBOOK_ASKED_TO_CLOSE, .fault = fault, .now_us = now_us};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_again(faultbook *book, uint64_t fault, uint64_t now_us) {
    faultbook_fact fact = {.what = FAULTBOOK_OPENED_AGAIN, .fault = fault, .now_us = now_us};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_none(faultbook *book, uint64_t fault, uint64_t yes) {
    faultbook_fact fact = {.what = FAULTBOOK_WAS_NONE, .fault = fault, .yes = yes, .now_us = FAULTBOOK_KIT_NOW};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_double(faultbook *book, uint64_t fault, uint64_t other) {
    faultbook_fact fact = {.what = FAULTBOOK_IS_A_DOUBLE, .fault = fault, .other = other, .now_us = FAULTBOOK_KIT_NOW};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_item_fact(faultbook *book, faultbook_what what, uint64_t item) {
    faultbook_fact fact = {.what = what, .item = faultbook_kit_item(item)};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_wait(faultbook *book, uint64_t item) {
    return faultbook_kit_item_fact(book, FAULTBOOK_ITEM_WAITS, item);
}

uint32_t faultbook_kit_land(faultbook *book, uint64_t item) {
    uint32_t rc = faultbook_kit_item_fact(book, FAULTBOOK_ITEM_GOES_TO_LANDING, item);
    return is_taken(rc) ? faultbook_kit_wait(book, item) : rc;
}

uint32_t faultbook_kit_back(faultbook *book, uint64_t item) {
    return faultbook_kit_item_fact(book, FAULTBOOK_WORK_WENT_BACK, item);
}

uint32_t faultbook_kit_ended(faultbook *book, uint64_t item, faultbook_work work) {
    faultbook_fact fact = {.what = FAULTBOOK_WORK_ENDED, .item = faultbook_kit_item(item), .work = work, .done = true};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_dropped(faultbook *book, uint64_t item, faultbook_work work) {
    faultbook_fact fact = {.what = FAULTBOOK_WORK_ENDED, .item = faultbook_kit_item(item), .work = work};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_sweep(faultbook *book, faultbook_what what, uint32_t project, uint64_t now_us) {
    faultbook_fact fact = {.what = what, .kind = FAULTBOOK_KIT_KIND, .project = project, .now_us = now_us};
    return faultbook_kit_try(book, &fact);
}

uint32_t faultbook_kit_repair(faultbook *book, uint64_t fault, uint64_t kind, uint64_t check) {
    uint32_t rc = faultbook_kit_open(book, fault, 0);
    if (is_taken(rc)) rc = faultbook_kit_kind(book, fault, kind);
    return is_taken(rc) ? faultbook_kit_choose(book, fault, FAULTBOOK_NEW_CHECK, check) : rc;
}

uint32_t faultbook_kit_guard(faultbook *book, uint64_t fault, uint64_t kind, uint64_t check) {
    uint32_t rc = faultbook_kit_repair(book, fault, kind, check);
    if (is_taken(rc)) rc = faultbook_kit_prove(book, fault, check);
    if (is_taken(rc)) rc = faultbook_kit_land(book, fault);
    return is_taken(rc) ? faultbook_kit_close(book, fault, FAULTBOOK_KIT_NOW) : rc;
}
