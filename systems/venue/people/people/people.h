#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_PEOPLE_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_PEOPLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/shared/venue_people/venue_people.h"

enum { PEOPLE_BATCH = 64, PEOPLE_ADD_TEXT_MAX = 68, PEOPLE_SEED_BYTES = 12 };

enum { PEOPLE_OWNERS_STATE_BYTES = 264, PEOPLE_OWNERS_RESERVED_BYTES = 3, PEOPLE_STATE_BYTES = 276 };

typedef struct people_seed {
    uint32_t next;
    uint8_t done;
    uint8_t reserved[3];
    uint32_t wake_s;
} people_seed;

typedef struct people_owners {
    uint8_t count;
    uint8_t email_bytes[PEOPLE_OWNERS_MAX];
    uint8_t reserved[PEOPLE_OWNERS_RESERVED_BYTES];
    char email[PEOPLE_OWNERS_MAX][PEOPLE_EMAIL_MAX];
} people_owners;

typedef struct people_state {
    people_seed seed;
    people_owners owners;
} people_state;

_Static_assert(sizeof(people_seed) == PEOPLE_SEED_BYTES, "the seed state is 12 bytes");
_Static_assert(offsetof(people_seed, done) == 4, "people_seed.done is at 4");
_Static_assert(offsetof(people_seed, wake_s) == 8, "people_seed.wake_s is at 8");
_Static_assert(sizeof(people_owners) == PEOPLE_OWNERS_STATE_BYTES, "the owners state is 264 bytes");
_Static_assert(offsetof(people_owners, email) == 8, "people_owners.email is at 8");
_Static_assert(sizeof(people_state) == PEOPLE_STATE_BYTES, "the module state is 276 bytes");

extern const ev_module people_module;

__attribute__((warn_unused_result)) bool people_name_ok(core_str_t name);
__attribute__((warn_unused_result)) bool people_email_ok(core_str_t email);
__attribute__((warn_unused_result)) bool people_owner_is(const people_owners *owners, const venue_people_people *people, const call_ticket *ticket);

#endif
