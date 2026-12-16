#ifndef SYSTEMS_HOUSE_CASES_CASES_EXPORT_CASES_EXPORT_H
#define SYSTEMS_HOUSE_CASES_CASES_EXPORT_CASES_EXPORT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/shared/house_access/house_access.h"

enum { CASES_EXPORT_ROWS = 16, CASES_EXPORT_OPEN = 8, CASES_EXPORT_BOOK_BYTES = 1048 };

enum { CASES_EXPORT_ARENA_BYTES = 98304, CASES_EXPORT_TEXT_BYTES = 1024 };

enum { CASES_EXPORT_OPEN_S = 300, CASES_EXPORT_KEEP_S = 39600 };

enum { CASES_EXPORT_FREE = 0, CASES_EXPORT_ASKED = 1, CASES_EXPORT_READY = 2, CASES_EXPORT_FAILED = 3 };

typedef struct cases_export_row {
    uint64_t stream;
    int64_t asked_us;
    uint32_t case_id;
    uint32_t editor;
    uint32_t bytes;
    uint8_t phase;
    uint8_t outcome;
    uint8_t reserved[2];
    uint8_t hash[CASES_HASH_BYTES];
} cases_export_row;

typedef struct cases_export_book {
    uint64_t starts;
    uint64_t erased_seq;
    uint32_t dropped;
    uint32_t reserved;
    cases_export_row rows[CASES_EXPORT_ROWS];
} cases_export_book;

typedef struct cases_export_state {
    cases_export_book book;
} cases_export_state;

typedef struct cases_export_scratch {
    _Alignas(16) unsigned char arena[CASES_EXPORT_ARENA_BYTES];
    char text[CASES_EXPORT_TEXT_BYTES];
    house_case_facts facts;
} cases_export_scratch;

_Static_assert(sizeof(cases_export_row) == 64, "an export row is 64 bytes");
_Static_assert(sizeof(cases_export_book) == CASES_EXPORT_BOOK_BYTES, "cases.exports is 1,048 bytes");

extern const ev_module cases_export_module;

const cases_export_row *cases_export_of_case(const cases_export_book *book, uint32_t case_id);
const cases_export_row *cases_export_of_hash(const cases_export_book *book, const uint8_t hash[CASES_HASH_BYTES]);
int64_t cases_export_until(int64_t asked_us);
bool cases_export_ready(const cases_export_row *row, int64_t now_us);
bool cases_export_held(const cases_export_book *book);

#endif
