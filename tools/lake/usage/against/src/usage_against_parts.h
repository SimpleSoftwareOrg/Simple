#ifndef TOOLS_LAKE_USAGE_AGAINST_SRC_USAGE_AGAINST_PARTS_H
#define TOOLS_LAKE_USAGE_AGAINST_SRC_USAGE_AGAINST_PARTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "tools/lake/usage/against/usage_against.h"

typedef struct usage_against_place {
    uint8_t program;
    uint8_t scope;
    const char *key;
} usage_against_place;

bool usage_against_has(const usage_against_side *side, uint32_t kind);
bool usage_against_add(usage_against_side *side, uint32_t kind, uint64_t number);
usage_against_group *usage_against_find(const usage_against *against, const usage_against_place *place);
usage_against_group *usage_against_group_of(usage_against *against, const usage_against_place *place);
bool usage_against_write(usage_against *against, core_buf_t *table);

#endif
