#ifndef SYSTEMS_HOUSE_CASES_CASES_AUDIT_CASES_AUDIT_H
#define SYSTEMS_HOUSE_CASES_CASES_AUDIT_CASES_AUDIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/cases/catalog/cases_catalog.h"

enum { CASES_AUDIT_ALLOWED_ROWS = 8192, CASES_AUDIT_REFUSED_ROWS = 2048, CASES_AUDIT_SINGLE_ROWS = 64, CASES_AUDIT_CASES = 1024 };

enum { CASES_AUDIT_ROW_BYTES = 48, CASES_AUDIT_STATE_BYTES = 499752 };

enum { CASES_AUDIT_SINGLE = 0, CASES_AUDIT_REST = 1 };

typedef struct cases_audit_row {
    int64_t time_us;
    int64_t first_us;
    uint32_t person;
    uint32_t case_id;
    uint32_t profile;
    uint32_t calls;
    int32_t day;
    uint16_t items;
    uint8_t action;
    uint8_t outcome;
    uint8_t caller;
    uint8_t rest;
    uint8_t why;
    uint8_t reserved;
    uint32_t media;
} cases_audit_row;

typedef struct cases_audit_older {
    uint32_t case_id;
    uint32_t calls;
} cases_audit_older;

typedef struct cases_audit_book {
    uint64_t allowed;
    uint64_t refused;
    uint64_t refused_older;
    uint32_t refused_rows;
    uint32_t steps_refused;
    uint32_t older_count;
    uint32_t reserved;
    cases_audit_older older[CASES_AUDIT_CASES];
    cases_audit_row allowed_rows[CASES_AUDIT_ALLOWED_ROWS];
    cases_audit_row refused_ring[CASES_AUDIT_REFUSED_ROWS];
} cases_audit_book;

typedef struct cases_audit_state {
    cases_audit_book book;
} cases_audit_state;

typedef struct cases_audit_want {
    uint32_t case_id;
    uint32_t profile;
    uint32_t person;
    int32_t from;
    int32_t until;
    bool refused;
    bool has_from;
    bool has_until;
} cases_audit_want;

_Static_assert(sizeof(cases_audit_row) == CASES_AUDIT_ROW_BYTES, "an audit row is 48 bytes");
_Static_assert(offsetof(cases_audit_book, allowed_rows) == 8232, "cases_audit_book.allowed_rows is at 8,232");
_Static_assert(sizeof(cases_audit_state) == CASES_AUDIT_STATE_BYTES, "cases.audit is 499,752 bytes");

extern const ev_module cases_audit_module;

__attribute__((warn_unused_result)) uint32_t cases_audit_held(const cases_audit_book *book, bool refused);
__attribute__((warn_unused_result)) const cases_audit_row *cases_audit_newest(const cases_audit_book *book, bool refused, uint32_t back);
__attribute__((warn_unused_result)) bool cases_audit_matches(const cases_audit_row *row, const cases_audit_want *want);
__attribute__((warn_unused_result)) uint64_t cases_audit_older_calls(const cases_audit_book *book, bool refused);
__attribute__((warn_unused_result)) uint32_t cases_audit_older_of(const cases_audit_book *book, uint32_t case_id);
__attribute__((warn_unused_result)) int32_t cases_audit_day(int64_t time_us);

#endif
