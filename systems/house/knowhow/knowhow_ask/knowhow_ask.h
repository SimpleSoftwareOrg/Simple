#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_ASK_KNOWHOW_ASK_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_ASK_KNOWHOW_ASK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_columns/knowhow_columns.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { KNOWHOW_ASK_ARENA_BYTES = 196608, KNOWHOW_ASK_TEXT_BYTES = 4096, KNOWHOW_ASK_HITS = 64 };

enum {
    KNOWHOW_ASK_PAGE_BYTES = 24000,
    KNOWHOW_ASK_PAGE_SLACK = 400,
    KNOWHOW_ASK_LIST_PAGE = 50,
    KNOWHOW_ASK_SEARCH_PAGE = 20,
    KNOWHOW_ASK_SNIPPET_BEFORE = 40,
    KNOWHOW_ASK_SNIPPET_BYTES = 120,
    KNOWHOW_ASK_WAIT_US = 60000000,
    KNOWHOW_ASK_UTC_OFFSET_S = 7200,
    KNOWHOW_ASK_STALE_DAYS = 180
};

enum {
    KNOWHOW_ASK_STEPS_MOST = 64,
    KNOWHOW_ASK_STEP_MAX = 1000,
    KNOWHOW_ASK_TAGS_MOST = 16,
    KNOWHOW_ASK_TAG_MAX = 64,
    KNOWHOW_ASK_NEEDLE_MAX = 256,
    KNOWHOW_ASK_ROOM = 8
};

typedef struct knowhow_ask_match {
    uint16_t index;
    uint16_t title;
    uint32_t hits;
} knowhow_ask_match;

typedef struct knowhow_ask_scratch {
    _Alignas(16) unsigned char arena[KNOWHOW_ASK_ARENA_BYTES];
    char text[KNOWHOW_ASK_TEXT_BYTES];
    char steps[KNOWHOW_STEPS_MAX + KNOWHOW_ASK_ROOM];
    char tags[KNOWHOW_TAGS_MAX + KNOWHOW_ASK_ROOM];
    knowhow_ask_match matches[KNOWHOW_KEEP_ARTICLES];
    uint32_t offsets[KNOWHOW_ASK_HITS];
} knowhow_ask_scratch;

_Static_assert(sizeof(knowhow_ask_scratch) == 221584, "the ask scratch is 221,584 bytes");

extern const ev_module knowhow_ask_module;

#endif
