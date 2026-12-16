#ifndef SYSTEMS_HOUSE_CASES_CASES_ASK_CASES_ASK_H
#define SYSTEMS_HOUSE_CASES_CASES_ASK_CASES_ASK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/cases/cases_file/cases_file_access.h"
#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/shared/house_access/house_access.h"

enum { CASES_ASK_ARENA_BYTES = 98304, CASES_ASK_TEXT_BYTES = 4096 };

enum {
    CASES_ASK_LIST_PAGE = 50,
    CASES_ASK_PAGE_BYTES = 24000,
    CASES_ASK_UTC_OFFSET_S = 7200,
    CASES_ASK_PEOPLE = 128
};

typedef struct cases_ask_scratch {
    _Alignas(16) unsigned char arena[CASES_ASK_ARENA_BYTES];
    char text[CASES_ASK_TEXT_BYTES];
    house_case_facts facts;
    cases_file_rights links;
} cases_ask_scratch;

_Static_assert(sizeof(cases_ask_scratch) == 109408, "the ask scratch is 109,408 bytes");

extern const ev_module cases_ask_module;

#endif
