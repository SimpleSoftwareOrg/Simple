#ifndef SYSTEMS_MONEY_MONEY_CATALOG_MONEY_OWNERS_H
#define SYSTEMS_MONEY_MONEY_CATALOG_MONEY_OWNERS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    MONEY_OWNERS_SET_BYTES = 8,
    MONEY_OWNERS_SET_RESERVED_BYTES = 3,
    MONEY_OWNERS_MAX = 4,
    MONEY_OWNER_EMAIL_MIN = 3,
    MONEY_OWNER_EMAIL_MAX = 64,
    MONEY_OWNERS_TAIL_MAX = MONEY_OWNERS_MAX * MONEY_OWNER_EMAIL_MAX
};

typedef struct money_owners_set {
    uint8_t count;
    uint8_t email_1_bytes;
    uint8_t email_2_bytes;
    uint8_t email_3_bytes;
    uint8_t email_4_bytes;
    uint8_t reserved[MONEY_OWNERS_SET_RESERVED_BYTES];
} money_owners_set;

_Static_assert(sizeof(money_owners_set) == MONEY_OWNERS_SET_BYTES, "money.owners_set is 8 bytes");
_Static_assert(offsetof(money_owners_set, reserved) == 5, "money_owners_set.reserved is at 5");

extern const ev_entry money_owners_set_entry;

#endif
