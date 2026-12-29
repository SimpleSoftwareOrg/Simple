#ifndef SYSTEMS_POSTING_EDITORIAL_CATALOG_EDITORIAL_NAMES_H
#define SYSTEMS_POSTING_EDITORIAL_CATALOG_EDITORIAL_NAMES_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/editorial_inputs/editorial_inputs.h"

enum {
    EDITORIAL_POST_NAMES_SET = 1 * EV_SCOPE_KINDS + 75,
    EDITORIAL_POST_NAMES_MOST = 8,
    EDITORIAL_POST_NAMES_ID_BYTES = 128,
    EDITORIAL_POST_NAMES_SET_BYTES = 152
};

typedef struct editorial_post_names_set {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_ids[EDITORIAL_POST_NAMES_ID_BYTES];
    uint8_t count;
    uint8_t reserved[7];
} editorial_post_names_set;

_Static_assert(EDITORIAL_POST_NAMES_ID_BYTES == EDITORIAL_POST_NAMES_MOST * EDITORIAL_ID_BYTES, "eight ids of sixteen bytes");
_Static_assert(sizeof(editorial_post_names_set) == EDITORIAL_POST_NAMES_SET_BYTES, "a post names set event is 152 bytes");

extern const ev_entry editorial_post_names_set_entry;

#endif
