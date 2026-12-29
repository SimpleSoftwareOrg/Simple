#ifndef SYSTEMS_HOUSE_CASES_CASES_DUE_CASES_DUE_H
#define SYSTEMS_HOUSE_CASES_CASES_DUE_CASES_DUE_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/cases/cases_file/cases_file.h"
#include "systems/house/cases/cases_keep/cases_keep.h"

enum { CASES_DUE_UTC_OFFSET_S = 7200, CASES_DUE_BOOK_BYTES = 16, CASES_DUE_AFTER_EDGE_S = 60, CASES_DUE_UNKNOWN_WAIT_S = 60 };

typedef struct cases_due_book {
    int32_t last_day;
    int32_t last_night;
    uint32_t ticks;
    uint32_t raised;
} cases_due_book;

typedef struct cases_due_state {
    cases_due_book book;
} cases_due_state;

typedef struct cases_due_world {
    const cases_book *book;
    const cases_people *people;
    const cases_actions *actions;
} cases_due_world;

typedef struct cases_due_dates {
    int32_t day;
    int32_t night;
} cases_due_dates;

typedef struct cases_due_counts {
    uint32_t due;
    uint32_t starts;
    uint32_t ends;
} cases_due_counts;

_Static_assert(sizeof(cases_due_book) == CASES_DUE_BOOK_BYTES, "cases.due is 16 bytes");

extern const ev_module cases_due_module;

__attribute__((warn_unused_result)) cases_due_counts cases_due_count(const cases_due_world *world, cases_due_dates from, cases_due_dates now);
__attribute__((warn_unused_result)) uint32_t cases_due_wake_s(uint32_t at_s);
__attribute__((warn_unused_result)) cases_due_dates cases_due_dates_at(uint32_t at_s);

#endif
