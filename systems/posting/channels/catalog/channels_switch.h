#ifndef SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_SWITCH_H
#define SYSTEMS_POSTING_CHANNELS_CATALOG_CHANNELS_SWITCH_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    CHANNELS_SWITCH_ASKED = 2 * EV_SCOPE_KINDS + 38,
    CHANNELS_SWITCH_ASKED_BYTES = 40,
    CHANNELS_SWITCH_CODE_BYTES = 16
};

static const uint32_t CHANNELS_SWITCH_BY_THE_SETTINGS = UINT32_MAX;

typedef struct channels_switch_asked {
    uint64_t conn;
    uint32_t person;
    uint32_t from;
    uint8_t code[CHANNELS_SWITCH_CODE_BYTES];
    uint8_t channel;
    uint8_t has_code;
    uint8_t reserved[6];
} channels_switch_asked;

_Static_assert(sizeof(channels_switch_asked) == CHANNELS_SWITCH_ASKED_BYTES, "a switch asked event is 40 bytes");

extern const ev_entry channels_switch_asked_entry;

#endif
