#ifndef APPS_FACTORY_HANDBACK_SRC_HANDBACK_WIRE_H
#define APPS_FACTORY_HANDBACK_SRC_HANDBACK_WIRE_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhandback/evhandback.h"
#include "lib/rt/evhost/evhost.h"

enum { HANDBACK_WIRE_MARK = 0x31424846, HANDBACK_WIRE_HEAD_BYTES = 72, HANDBACK_WIRE_NAME_BYTES = 68 };

enum { HANDBACK_WIRE_KIND_BYTES = 80, HANDBACK_WIRE_SKIP_BYTES = 4 };

enum {
    HANDBACK_HELLO = 1,
    HANDBACK_OPEN = 2,
    HANDBACK_PUSH = 3,
    HANDBACK_RUN = 4,
    HANDBACK_LOOK = 5,
    HANDBACK_CLOSE = 6
};

typedef struct handback_message {
    uint32_t mark;
    uint32_t operation;
    int32_t result;
    uint32_t bytes;
    uint32_t steps;
    uint32_t more;
    uint16_t system;
    uint16_t kind;
    uint16_t count;
    uint16_t question;
    uint16_t future_systems;
    uint16_t ahead_catalogs;
    uint16_t max_reason;
    uint16_t reserved;
    uint64_t skipped;
    uint64_t seq;
    uint64_t offset;
    uint64_t value;
} handback_message;

typedef struct handback_wire_kind {
    uint16_t system;
    uint16_t kind;
    char name[HANDBACK_WIRE_NAME_BYTES];
    uint64_t count;
} handback_wire_kind;

_Static_assert(sizeof(handback_message) == HANDBACK_WIRE_HEAD_BYTES, "the message head is 72 bytes for every version");
_Static_assert(sizeof(handback_wire_kind) == HANDBACK_WIRE_KIND_BYTES, "a skipped kind is 80 bytes for every version");
_Static_assert(sizeof(evhost_skip_kind) == HANDBACK_WIRE_SKIP_BYTES, "a kind to skip is 4 bytes for every version");
_Static_assert(HANDBACK_WIRE_NAME_BYTES >= EVHOST_NAME_BYTES, "a system name fits");

#endif
