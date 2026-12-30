#ifndef LIB_DRV_PAGESERVE_FELT_PAGESERVE_GIVEN_H
#define LIB_DRV_PAGESERVE_FELT_PAGESERVE_GIVEN_H

#include <stdint.h>

#include "lib/io/reqtime/row/timetap.h"

enum { PAGESERVE_NUMBERS = 1024 };

typedef struct pageserve_given {
    uint64_t numbers[PAGESERVE_NUMBERS];
    uint32_t persons[PAGESERVE_NUMBERS];
    uint32_t next;
    uint32_t reserved;
} pageserve_given;

void pageserve_given_add(pageserve_given *given, uint64_t number, uint32_t person);
void pageserve_given_own(const pageserve_given *given, uint32_t person, timetap *tap);

#endif
