#ifndef LIB_MOD_CALLER_CATALOG_CALLER_CHECKS_H
#define LIB_MOD_CALLER_CATALOG_CALLER_CHECKS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/caller/catalog/caller_catalog.h"

__attribute__((warn_unused_result)) bool caller_ask_sealed_sound(const caller_ask_sealed *ask);
__attribute__((warn_unused_result)) bool caller_known_sealed_sound(const caller_known_sealed *known);
__attribute__((warn_unused_result)) bool caller_refused_sealed_sound(const caller_refused_sealed *refused);
__attribute__((warn_unused_result)) bool caller_is_of_start(uint64_t conn, uint64_t starts);

#endif
