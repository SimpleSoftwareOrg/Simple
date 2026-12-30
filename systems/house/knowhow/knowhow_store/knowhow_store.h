#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_STORE_KNOWHOW_STORE_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_STORE_KNOWHOW_STORE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"

enum { KNOWHOW_STORE_ROWS = 64, KNOWHOW_STORE_POOL_BYTES = 524288, KNOWHOW_STORE_TEXTS_BYTES = 525328 };

typedef struct knowhow_store_row {
    uint32_t article;
    uint32_t version;
    uint32_t bytes;
    uint32_t reserved;
} knowhow_store_row;

typedef struct knowhow_store_texts {
    uint32_t count;
    uint32_t used;
    uint32_t dropped;
    uint32_t reserved;
    knowhow_store_row rows[KNOWHOW_STORE_ROWS];
    char pool[KNOWHOW_STORE_POOL_BYTES];
} knowhow_store_texts;

typedef struct knowhow_store_state {
    knowhow_store_texts texts;
} knowhow_store_state;

_Static_assert(sizeof(knowhow_store_texts) == KNOWHOW_STORE_TEXTS_BYTES, "knowhow.unstored is 525,328 bytes");

extern const ev_module knowhow_store_module;

__attribute__((warn_unused_result)) bool knowhow_store_text_of(const knowhow_store_texts *texts, uint32_t article, uint32_t version, core_str_t *text);

#endif
