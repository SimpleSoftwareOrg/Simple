#ifndef LIB_MOD_BUILDWORK_CATALOG_SRC_BUILDWORK_RULES_H
#define LIB_MOD_BUILDWORK_CATALOG_SRC_BUILDWORK_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/buildwork/catalog/buildwork_catalog.h"

typedef enum buildwork_must { BUILDWORK_NEVER = 0, BUILDWORK_ALWAYS, BUILDWORK_EITHER } buildwork_must;

__attribute__((warn_unused_result)) bool buildwork_must_holds(buildwork_must must, uint64_t value);
__attribute__((warn_unused_result)) bool buildwork_digest_set(const uint8_t digest[BUILDWORK_DIGEST_BYTES]);
__attribute__((warn_unused_result)) uint32_t buildwork_mode_count(uint32_t modes);

#endif
