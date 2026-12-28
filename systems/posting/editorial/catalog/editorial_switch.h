#ifndef SYSTEMS_POSTING_EDITORIAL_CATALOG_EDITORIAL_SWITCH_H
#define SYSTEMS_POSTING_EDITORIAL_CATALOG_EDITORIAL_SWITCH_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    EDITORIAL_SWITCH_AGREED = 1 * EV_SCOPE_KINDS + 74,
    EDITORIAL_SWITCH_AGREED_BYTES = 40,
    EDITORIAL_SWITCH_CODE_BYTES = 16
};

typedef struct editorial_switch_agreed {
    uint64_t conn;
    uint32_t person;
    uint32_t count;
    uint8_t code[EDITORIAL_SWITCH_CODE_BYTES];
    uint8_t channel;
    uint8_t reserved[7];
} editorial_switch_agreed;

_Static_assert(sizeof(editorial_switch_agreed) == EDITORIAL_SWITCH_AGREED_BYTES, "a switch agreed event is 40 bytes");

extern const ev_entry editorial_switch_agreed_entry;

#endif
