#ifndef LIB_MOD_RESILIENCE_CATALOG_SRC_RESILIENCE_SET_H
#define LIB_MOD_RESILIENCE_CATALOG_SRC_RESILIENCE_SET_H

#include <stdbool.h>

#include "lib/mod/resilience/catalog/resilience_codes.h"

bool resilience_set_named(const char set[RESILIENCE_SET_BYTES]);
bool resilience_set_sound(const char set[RESILIENCE_SET_BYTES]);

#endif
