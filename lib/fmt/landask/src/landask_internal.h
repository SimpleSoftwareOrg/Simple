#ifndef LIB_FMT_LANDASK_SRC_LANDASK_INTERNAL_H
#define LIB_FMT_LANDASK_SRC_LANDASK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/landask/landask.h"

__attribute__((warn_unused_result)) bool landask_same(const uint8_t *left, const uint8_t *right);
__attribute__((warn_unused_result)) bool landask_is_set(const buildask_digest *digest);

#endif
