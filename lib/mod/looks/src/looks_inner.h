#ifndef LIB_MOD_LOOKS_SRC_LOOKS_INNER_H
#define LIB_MOD_LOOKS_SRC_LOOKS_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/looks/looks.h"

__attribute__((warn_unused_result)) bool looks_room_for(const looks_day *state, uint32_t person, int64_t time_us);

#endif
