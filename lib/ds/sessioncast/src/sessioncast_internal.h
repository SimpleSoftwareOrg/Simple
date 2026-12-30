#ifndef LIB_DS_SESSIONCAST_SRC_SESSIONCAST_INTERNAL_H
#define LIB_DS_SESSIONCAST_SRC_SESSIONCAST_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/sessioncast/sessioncast.h"

__attribute__((warn_unused_result)) uint32_t sessioncast_narrowest(const sessioncast_who *who);
__attribute__((warn_unused_result)) sessioncast_key sessioncast_key_of(const sessioncast_who *who, uint32_t width);
__attribute__((warn_unused_result)) bool sessioncast_holds(const sessioncast_row *row, const sessioncast_key *key);
__attribute__((warn_unused_result)) uint32_t sessioncast_slots(uint32_t capacity);
__attribute__((warn_unused_result)) uint32_t sessioncast_slot(const sessioncast_key *key, uint32_t step, uint32_t capacity);

#endif
