#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_COMPOSE_POSTING_COMPOSE_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_COMPOSE_POSTING_COMPOSE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    POSTING_COMPOSE_TOOL = 22,
    POSTING_COMPOSE_KEY_MAX = 64
};

extern const ev_module posting_compose_module;

bool posting_compose_event_id(uint8_t brand, core_str_t key, uint8_t out[EDITORIAL_ID_BYTES]);
bool posting_compose_utf16_units(core_str_t text, uint64_t *units);

#endif
