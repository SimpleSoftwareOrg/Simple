#ifndef LIB_DS_FAULTBOOK_TESTS_FAULTBOOK_KIT_H
#define LIB_DS_FAULTBOOK_TESTS_FAULTBOOK_KIT_H

#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"

enum {
    FAULTBOOK_KIT_KIND = 70,
    FAULTBOOK_KIT_OTHER_KIND = 71,
    FAULTBOOK_KIT_CHECK = 900,
    FAULTBOOK_KIT_OTHER_CHECK = 901,
    FAULTBOOK_KIT_ANSWER_YES = 33,
    FAULTBOOK_KIT_WRITERS = 5000,
    FAULTBOOK_KIT_ANSWERS = 7000,
    FAULTBOOK_KIT_PROJECT = 2,
    FAULTBOOK_KIT_OTHER_PROJECT = 3,
    FAULTBOOK_KIT_BYTES_CHANGED = 1000
};

static const uint64_t FAULTBOOK_KIT_NOW = 1728000000000000;
static const uint64_t FAULTBOOK_KIT_END = 1730592000000000;

__attribute__((warn_unused_result)) uint32_t faultbook_kit_try(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_item faultbook_kit_item(uint64_t seq);
__attribute__((warn_unused_result)) faultbook_fact faultbook_kit_opening(uint64_t fault, uint64_t earlier);
__attribute__((warn_unused_result)) faultbook_fact faultbook_kit_answer(uint64_t fault, uint64_t check, uint64_t made_in);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_open(faultbook *book, uint64_t fault, uint64_t earlier);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_kind(faultbook *book, uint64_t fault, uint64_t kind);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_choose(faultbook *book, uint64_t fault, faultbook_answer answer, uint64_t check);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_choose_in(faultbook *book, uint64_t fault, uint64_t check, uint64_t made_in);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_prove(faultbook *book, uint64_t fault, uint64_t check);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_excuse(faultbook *book, uint64_t fault, uint64_t yes, uint64_t until_us);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_close(faultbook *book, uint64_t fault, uint64_t now_us);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_again(faultbook *book, uint64_t fault, uint64_t now_us);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_none(faultbook *book, uint64_t fault, uint64_t yes);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_double(faultbook *book, uint64_t fault, uint64_t other);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_item_fact(faultbook *book, faultbook_what what, uint64_t item);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_wait(faultbook *book, uint64_t item);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_land(faultbook *book, uint64_t item);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_back(faultbook *book, uint64_t item);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_ended(faultbook *book, uint64_t item, faultbook_work work);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_dropped(faultbook *book, uint64_t item, faultbook_work work);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_sweep(faultbook *book, faultbook_what what, uint32_t project, uint64_t now_us);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_repair(faultbook *book, uint64_t fault, uint64_t kind, uint64_t check);
__attribute__((warn_unused_result)) uint32_t faultbook_kit_guard(faultbook *book, uint64_t fault, uint64_t kind, uint64_t check);

#endif
