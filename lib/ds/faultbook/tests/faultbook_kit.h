#ifndef LIB_DS_FAULTBOOK_TESTS_FAULTBOOK_KIT_H
#define LIB_DS_FAULTBOOK_TESTS_FAULTBOOK_KIT_H

#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"

enum {
    FAULTBOOK_KIT_TODAY = 20000,
    FAULTBOOK_KIT_END = 20030,
    FAULTBOOK_KIT_KIND = 70,
    FAULTBOOK_KIT_OTHER_KIND = 71,
    FAULTBOOK_KIT_CHECK = 900,
    FAULTBOOK_KIT_OTHER_CHECK = 901,
    FAULTBOOK_KIT_ANSWER_YES = 33,
    FAULTBOOK_KIT_WRITERS = 5000,
    FAULTBOOK_KIT_BYTES_CHANGED = 1000
};

uint32_t faultbook_kit_try(faultbook *book, const faultbook_fact *fact);
faultbook_fact faultbook_kit_opening(uint64_t fault, uint64_t earlier);
uint32_t faultbook_kit_open(faultbook *book, uint64_t fault, uint64_t earlier);
uint32_t faultbook_kit_kind(faultbook *book, uint64_t fault, uint64_t kind);
uint32_t faultbook_kit_choose(faultbook *book, uint64_t fault, faultbook_answer answer, uint64_t check);
uint32_t faultbook_kit_prove(faultbook *book, uint64_t fault, uint64_t check);
uint32_t faultbook_kit_excuse(faultbook *book, uint64_t fault, uint64_t yes, uint32_t until_day);
uint32_t faultbook_kit_close(faultbook *book, uint64_t fault, uint32_t day);
uint32_t faultbook_kit_again(faultbook *book, uint64_t fault, uint32_t day);
uint32_t faultbook_kit_swept(faultbook *book, uint64_t kind);
uint32_t faultbook_kit_repair(faultbook *book, uint64_t fault, uint64_t kind, uint64_t check);
uint32_t faultbook_kit_guard(faultbook *book, uint64_t fault, uint64_t kind, uint64_t check);

#endif
