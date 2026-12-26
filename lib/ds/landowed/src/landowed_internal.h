#ifndef LIB_DS_LANDOWED_SRC_LANDOWED_INTERNAL_H
#define LIB_DS_LANDOWED_SRC_LANDOWED_INTERNAL_H

#include <stdint.h>

#include "lib/ds/landowed/landowed.h"

uint32_t landowed_offer_of(const landowed *table, uint32_t change);
uint32_t landowed_row_of(const landowed *table, const landowed_red *red);

#endif
