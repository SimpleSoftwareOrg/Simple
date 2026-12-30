#ifndef LIB_MOD_LOOKS_LOOKS_H
#define LIB_MOD_LOOKS_LOOKS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/looks/catalog/looks_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { LOOKS_DAY_MOST = 200, LOOKS_PEOPLE_MOST = 128 };

typedef struct looks_person {
    uint32_t person;
    uint32_t day;
    uint32_t opened;
    uint32_t over;
} looks_person;

typedef struct looks_day {
    uint32_t waiting;
    uint32_t reserved;
    looks_person rows[LOOKS_PEOPLE_MOST];
} looks_day;

typedef struct looks_state {
    looks_day day;
} looks_state;

typedef struct looks_wait {
    looks_asked asked;
    uint32_t waits;
    uint32_t reserved;
} looks_wait;

_Static_assert(sizeof(looks_person) == 16, "the day of one person is 16 bytes");
_Static_assert(sizeof(looks_state) == 2056, "the state is 2,056 bytes");
_Static_assert(sizeof(looks_wait) == 40, "a question that waits is 40 bytes");

extern const ev_module looks_module;

__attribute__((warn_unused_result)) const looks_person *looks_person_of(const looks_day *state, uint32_t person);
void looks_begin(looks_wait *wait, const looks_asked *asked);
__attribute__((warn_unused_result)) bool looks_may_open(looks_wait *waits, uint32_t count, const looks_noted *noted, uint32_t *place);

#endif
