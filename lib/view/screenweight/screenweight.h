#ifndef LIB_VIEW_SCREENWEIGHT_SCREENWEIGHT_H
#define LIB_VIEW_SCREENWEIGHT_SCREENWEIGHT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/jdom/jdom.h"

enum { SCREENWEIGHT_DEPTH_MAX = 16, SCREENWEIGHT_STEPS_MAX = 768, SCREENWEIGHT_PART_MAX = 16384 };

typedef struct screenweight_bulk {
    uint64_t values;
    uint64_t keys;
    uint64_t texts;
    uint64_t bytes;
    uint64_t pieces;
    uint64_t paths;
    uint64_t calls;
    uint64_t numbers;
    uint64_t longest_key;
    uint64_t written;
} screenweight_bulk;

typedef struct screenweight {
    uint64_t kept;
    uint64_t sent;
} screenweight;

__attribute__((warn_unused_result)) bool screenweight_bulk_of(screenweight_bulk *bulk, const json_value_t *root);
__attribute__((warn_unused_result)) bool screenweight_bulk_under(screenweight_bulk *bulk, const json_value_t *root, uint64_t path);
__attribute__((warn_unused_result)) bool screenweight_add(screenweight *weight, const json_value_t *part);

#endif
