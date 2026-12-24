#ifndef LIB_DS_LANDLINE_SRC_LANDLINE_INTERNAL_H
#define LIB_DS_LANDLINE_SRC_LANDLINE_INTERNAL_H

#include <stdint.h>

#include "lib/ds/landline/landline.h"

uint64_t landline_mix(uint64_t digest, uint32_t number);
uint32_t landline_find(const landline *line, uint32_t seat);
void landline_put(landline *line, const landline_change *change);
void landline_take(landline *line, uint32_t first, uint32_t count);

#endif
