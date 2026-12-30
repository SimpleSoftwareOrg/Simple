#ifndef SYSTEMS_VENUE_PEOPLE_CATALOG_PEOPLE_AREAS_H
#define SYSTEMS_VENUE_PEOPLE_CATALOG_PEOPLE_AREAS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/view/may/may.h"

enum {
    PEOPLE_AREA_GUESTS = 1,
    PEOPLE_AREA_CONTACTS = 2,
    PEOPLE_AREA_ROSTER = 3,
    PEOPLE_AREA_PAY = 4,
    PEOPLE_AREA_NIGHT = 5,
    PEOPLE_AREA_BANK = 6,
    PEOPLE_AREA_STOCK = 7,
    PEOPLE_AREA_TILL = 8,
    PEOPLE_AREA_SELL_KEPT = 9,
    PEOPLE_AREA_CORRECT_KEPT = 10
};

enum { PEOPLE_FILL_FROM_S = 0, PEOPLE_FILL_UNTIL_S = 0, PEOPLE_FILL_MOST_S = 43200 };

typedef struct people_area_pair {
    uint16_t first;
    uint16_t second;
    uint32_t reserved;
    const char *says;
} people_area_pair;

typedef struct people_area_pairs {
    const people_area_pair *rows;
    size_t count;
} people_area_pairs;

_Static_assert(PEOPLE_FILL_FROM_S >= 0 && PEOPLE_FILL_FROM_S <= PEOPLE_FILL_UNTIL_S, "the filling window ends after it begins");
_Static_assert(PEOPLE_FILL_UNTIL_S - PEOPLE_FILL_FROM_S <= PEOPLE_FILL_MOST_S, "the filling window is at most 12 hours");

extern const may_areas people_areas;
extern const people_area_pairs people_pairs_that_tell;

#endif
