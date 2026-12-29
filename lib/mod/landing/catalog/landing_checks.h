#ifndef LIB_MOD_LANDING_CATALOG_LANDING_CHECKS_H
#define LIB_MOD_LANDING_CATALOG_LANDING_CHECKS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

__attribute__((warn_unused_result)) bool landing_sound(const ev_entry *entry, ev_bytes payload);
__attribute__((warn_unused_result)) bool landing_word_read(core_str_t text, uint8_t *kind, uint64_t *number);

#endif
