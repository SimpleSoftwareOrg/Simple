#ifndef LIB_DS_SCOREBOOK_SRC_SCOREBOOK_INTERNAL_H
#define LIB_DS_SCOREBOOK_SRC_SCOREBOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/scorebook/scorebook.h"

__attribute__((warn_unused_result)) bool scorebook_has(const scorebook_piece *piece, uint32_t marks);
__attribute__((warn_unused_result)) uint64_t scorebook_plus(uint64_t left, uint64_t right);

#endif
