#ifndef LIB_MOD_EXPLORE_CATALOG_SRC_EXPLORE_DIGEST_H
#define LIB_MOD_EXPLORE_CATALOG_SRC_EXPLORE_DIGEST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/explore/catalog/explore_catalog.h"

__attribute__((warn_unused_result)) bool explore_digest_set(const uint8_t digest[EXPLORE_DIGEST_BYTES]);

#endif
