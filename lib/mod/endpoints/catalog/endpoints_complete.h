#ifndef LIB_MOD_ENDPOINTS_CATALOG_ENDPOINTS_COMPLETE_H
#define LIB_MOD_ENDPOINTS_CATALOG_ENDPOINTS_COMPLETE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/view/declare/declare.h"

typedef struct endpoints_gap {
    uint32_t wanted;
    uint32_t held;
    const char *first;
} endpoints_gap;

__attribute__((warn_unused_result)) bool endpoints_complete(const endpoints_state *state, const declare_table *table);
__attribute__((warn_unused_result)) endpoints_gap endpoints_missing(const endpoints_state *state, const declare_table *table);

#endif
