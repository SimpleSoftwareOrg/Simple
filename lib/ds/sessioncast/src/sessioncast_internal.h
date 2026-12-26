#ifndef LIB_DS_SESSIONCAST_SRC_SESSIONCAST_INTERNAL_H
#define LIB_DS_SESSIONCAST_SRC_SESSIONCAST_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/sessioncast/sessioncast.h"

uint32_t sessioncast_narrowest(const sessioncast_who *who);
sessioncast_key sessioncast_key_of(const sessioncast_who *who, uint32_t width);
bool sessioncast_holds(const sessioncast_row *row, const sessioncast_key *key);
uint32_t sessioncast_slots(uint32_t capacity);
uint32_t sessioncast_slot(const sessioncast_key *key, uint32_t step, uint32_t capacity);

#endif
