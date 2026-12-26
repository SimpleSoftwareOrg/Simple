#ifndef LIB_MOD_MEMBERS_CATALOG_MEMBERS_CATALOG_H
#define LIB_MOD_MEMBERS_CATALOG_MEMBERS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { PEOPLE_ADDRESS_MOST = 254, PEOPLE_NAME_MOST = 128, PEOPLE_SEAL_MOST = 40, PEOPLE_DIGEST_BYTES = 32, PEOPLE_MADE_BY_BYTES = 5 };

enum {
    PEOPLE_ADDRESS_HELD_MOST = PEOPLE_ADDRESS_MOST + PEOPLE_SEAL_MOST,
    PEOPLE_NAME_HELD_MOST = PEOPLE_NAME_MOST + PEOPLE_SEAL_MOST
};

enum { PEOPLE_PLAIN = 1, PEOPLE_SEALED = 2 };

enum { PEOPLE_KEY_OF_PERSON = 1, PEOPLE_KEY_OF_INVITATION = 2 };

enum { PEOPLE_NEW_DIGEST_KEY = 1, PEOPLE_NEW_KEY_VERSION = 2, PEOPLE_NEW_TEXT = 3 };

enum { PEOPLE_OWNERS_MOST = 8, PEOPLE_MOST = 128, PEOPLE_INVITES_MOST = 32 };

enum { PEOPLE_TEAM_ROWS_MOST = 1024, PEOPLE_TEAMS_PER_PERSON = 32 };

enum { PEOPLE_OWNERS_BYTES_MOST = PEOPLE_OWNERS_MOST * PEOPLE_DIGEST_BYTES };

enum { PEOPLE_BY_CODE = 1, PEOPLE_BY_TOUCH = 2 };

enum { PEOPLE_TAKEN_OUT = 1, PEOPLE_LEFT = 2, PEOPLE_ERASED = 3 };

enum { PEOPLE_TEAM_TAKEN_OUT = 1, PEOPLE_TEAM_WENT = 2, PEOPLE_TEAM_REMOVED = 3 };

enum { PEOPLE_INVITE_USED = 1, PEOPLE_INVITE_WITHDRAWN = 2, PEOPLE_INVITE_LATE = 3 };

enum {
    PEOPLE_INVITE_NOT_WITHDRAWN = 0,
    PEOPLE_INVITE_BY_HAND = 1,
    PEOPLE_INVITE_REPLACED = 2,
    PEOPLE_INVITE_INVITER_GONE = 3
};

typedef struct people_owner {
    uint8_t address_digest[PEOPLE_DIGEST_BYTES];
} people_owner;

typedef struct people_owners_set {
    uint8_t count;
    uint8_t reserved;
    uint16_t digest_key;
    uint32_t bytes;
} people_owners_set;

typedef struct people_owner_accepted {
    uint64_t act;
    uint32_t person;
    uint8_t how;
    uint8_t reserved[3];
} people_owner_accepted;

typedef struct people_person_added {
    uint64_t act;
    uint32_t person;
    uint32_t by_person;
    uint32_t invite;
    uint16_t address_bytes;
    uint16_t name_bytes;
    uint8_t address_digest[PEOPLE_DIGEST_BYTES];
    uint16_t digest_key;
    uint8_t held;
    uint8_t seal_version;
    uint8_t key_sort;
    uint8_t reserved[3];
} people_person_added;

typedef struct people_person_removed {
    uint32_t person;
    uint32_t by_person;
    uint8_t why;
    uint8_t reserved[7];
} people_person_removed;

typedef struct people_team_joined {
    uint64_t act;
    uint32_t person;
    uint32_t project;
} people_team_joined;

typedef struct people_team_left {
    uint32_t person;
    uint32_t project;
    uint32_t by_person;
    uint8_t why;
    uint8_t reserved[3];
} people_team_left;

typedef struct people_invite_made {
    int64_t until_us;
    uint32_t invite;
    uint32_t by_person;
    uint8_t code_digest[PEOPLE_DIGEST_BYTES];
    uint8_t address_digest[PEOPLE_DIGEST_BYTES];
    uint16_t address_bytes;
    uint16_t name_bytes;
    uint16_t digest_key;
    uint8_t held;
    uint8_t seal_version;
    uint8_t key_sort;
    uint8_t reserved[7];
} people_invite_made;

typedef struct people_invite_ended {
    uint32_t invite;
    uint32_t by_person;
    uint8_t how;
    uint8_t why;
    uint8_t reserved[6];
} people_invite_ended;

typedef struct people_person_sealed {
    uint8_t address_digest[PEOPLE_DIGEST_BYTES];
    uint32_t person;
    uint32_t by_person;
    uint16_t address_bytes;
    uint16_t name_bytes;
    uint16_t digest_key;
    uint8_t held;
    uint8_t seal_version;
    uint8_t key_sort;
    uint8_t why;
    uint8_t reserved[6];
} people_person_sealed;

typedef struct people_invite_sealed {
    uint8_t address_digest[PEOPLE_DIGEST_BYTES];
    uint32_t invite;
    uint32_t by_person;
    uint16_t address_bytes;
    uint16_t name_bytes;
    uint16_t digest_key;
    uint8_t held;
    uint8_t seal_version;
    uint8_t key_sort;
    uint8_t why;
    uint8_t reserved[6];
} people_invite_sealed;

typedef struct people_owners {
    uint32_t count;
    uint16_t digest_key;
    uint16_t reserved;
    people_owner rows[PEOPLE_OWNERS_MOST];
} people_owners;

typedef struct people_person {
    uint32_t person;
    uint16_t address_bytes;
    uint16_t name_bytes;
    uint16_t digest_key;
    uint8_t held;
    uint8_t seal_version;
    uint8_t owner;
    uint8_t made_by[PEOPLE_MADE_BY_BYTES];
    uint8_t address_digest[PEOPLE_DIGEST_BYTES];
    char address[PEOPLE_ADDRESS_HELD_MOST];
    char name[PEOPLE_NAME_HELD_MOST];
} people_person;

typedef struct people_members {
    uint32_t count;
    uint32_t last;
    people_person rows[PEOPLE_MOST];
} people_members;

typedef struct people_team_row {
    int64_t since_us;
    uint64_t act;
    uint32_t person;
    uint32_t project;
} people_team_row;

typedef struct people_teams {
    uint32_t count;
    uint32_t reserved;
    people_team_row rows[PEOPLE_TEAM_ROWS_MOST];
} people_teams;

typedef struct people_invite {
    int64_t until_us;
    uint32_t invite;
    uint32_t by_person;
    uint16_t address_bytes;
    uint16_t name_bytes;
    uint16_t digest_key;
    uint8_t held;
    uint8_t seal_version;
    uint8_t reserved[2];
    uint8_t code_digest[PEOPLE_DIGEST_BYTES];
    uint8_t address_digest[PEOPLE_DIGEST_BYTES];
    char address[PEOPLE_ADDRESS_HELD_MOST];
    char name[PEOPLE_NAME_HELD_MOST];
} people_invite;

typedef struct people_invites {
    uint32_t count;
    uint32_t last;
    people_invite rows[PEOPLE_INVITES_MOST];
} people_invites;

_Static_assert(sizeof(people_owners_set) == 8, "people_owners_set is 8 bytes");
_Static_assert(offsetof(people_owners_set, count) == 0, "people_owners_set.count is at 0");
_Static_assert(offsetof(people_owners_set, reserved) == 1, "people_owners_set.reserved is at 1");
_Static_assert(offsetof(people_owners_set, digest_key) == 2, "people_owners_set.digest_key is at 2");
_Static_assert(offsetof(people_owners_set, bytes) == 4, "people_owners_set.bytes is at 4");

_Static_assert(sizeof(people_owner_accepted) == 16, "people_owner_accepted is 16 bytes");
_Static_assert(offsetof(people_owner_accepted, act) == 0, "people_owner_accepted.act is at 0");
_Static_assert(offsetof(people_owner_accepted, person) == 8, "people_owner_accepted.person is at 8");
_Static_assert(offsetof(people_owner_accepted, how) == 12, "people_owner_accepted.how is at 12");
_Static_assert(offsetof(people_owner_accepted, reserved) == 13, "people_owner_accepted.reserved is at 13");

_Static_assert(sizeof(people_person_added) == 64, "people_person_added is 64 bytes");
_Static_assert(offsetof(people_person_added, act) == 0, "people_person_added.act is at 0");
_Static_assert(offsetof(people_person_added, person) == 8, "people_person_added.person is at 8");
_Static_assert(offsetof(people_person_added, by_person) == 12, "people_person_added.by_person is at 12");
_Static_assert(offsetof(people_person_added, invite) == 16, "people_person_added.invite is at 16");
_Static_assert(offsetof(people_person_added, address_bytes) == 20, "people_person_added.address_bytes is at 20");
_Static_assert(offsetof(people_person_added, name_bytes) == 22, "people_person_added.name_bytes is at 22");
_Static_assert(offsetof(people_person_added, address_digest) == 24, "people_person_added.address_digest is at 24");
_Static_assert(offsetof(people_person_added, digest_key) == 56, "people_person_added.digest_key is at 56");
_Static_assert(offsetof(people_person_added, held) == 58, "people_person_added.held is at 58");
_Static_assert(offsetof(people_person_added, seal_version) == 59, "people_person_added.seal_version is at 59");
_Static_assert(offsetof(people_person_added, key_sort) == 60, "people_person_added.key_sort is at 60");
_Static_assert(offsetof(people_person_added, reserved) == 61, "people_person_added.reserved is at 61");

_Static_assert(sizeof(people_person_removed) == 16, "people_person_removed is 16 bytes");
_Static_assert(offsetof(people_person_removed, person) == 0, "people_person_removed.person is at 0");
_Static_assert(offsetof(people_person_removed, by_person) == 4, "people_person_removed.by_person is at 4");
_Static_assert(offsetof(people_person_removed, why) == 8, "people_person_removed.why is at 8");
_Static_assert(offsetof(people_person_removed, reserved) == 9, "people_person_removed.reserved is at 9");

_Static_assert(sizeof(people_team_joined) == 16, "people_team_joined is 16 bytes");
_Static_assert(offsetof(people_team_joined, act) == 0, "people_team_joined.act is at 0");
_Static_assert(offsetof(people_team_joined, person) == 8, "people_team_joined.person is at 8");
_Static_assert(offsetof(people_team_joined, project) == 12, "people_team_joined.project is at 12");

_Static_assert(sizeof(people_team_left) == 16, "people_team_left is 16 bytes");
_Static_assert(offsetof(people_team_left, person) == 0, "people_team_left.person is at 0");
_Static_assert(offsetof(people_team_left, project) == 4, "people_team_left.project is at 4");
_Static_assert(offsetof(people_team_left, by_person) == 8, "people_team_left.by_person is at 8");
_Static_assert(offsetof(people_team_left, why) == 12, "people_team_left.why is at 12");
_Static_assert(offsetof(people_team_left, reserved) == 13, "people_team_left.reserved is at 13");

_Static_assert(sizeof(people_invite_made) == 96, "people_invite_made is 96 bytes");
_Static_assert(offsetof(people_invite_made, until_us) == 0, "people_invite_made.until_us is at 0");
_Static_assert(offsetof(people_invite_made, invite) == 8, "people_invite_made.invite is at 8");
_Static_assert(offsetof(people_invite_made, by_person) == 12, "people_invite_made.by_person is at 12");
_Static_assert(offsetof(people_invite_made, code_digest) == 16, "people_invite_made.code_digest is at 16");
_Static_assert(offsetof(people_invite_made, address_digest) == 48, "people_invite_made.address_digest is at 48");
_Static_assert(offsetof(people_invite_made, address_bytes) == 80, "people_invite_made.address_bytes is at 80");
_Static_assert(offsetof(people_invite_made, name_bytes) == 82, "people_invite_made.name_bytes is at 82");
_Static_assert(offsetof(people_invite_made, digest_key) == 84, "people_invite_made.digest_key is at 84");
_Static_assert(offsetof(people_invite_made, held) == 86, "people_invite_made.held is at 86");
_Static_assert(offsetof(people_invite_made, seal_version) == 87, "people_invite_made.seal_version is at 87");
_Static_assert(offsetof(people_invite_made, key_sort) == 88, "people_invite_made.key_sort is at 88");
_Static_assert(offsetof(people_invite_made, reserved) == 89, "people_invite_made.reserved is at 89");

_Static_assert(sizeof(people_invite_ended) == 16, "people_invite_ended is 16 bytes");
_Static_assert(offsetof(people_invite_ended, invite) == 0, "people_invite_ended.invite is at 0");
_Static_assert(offsetof(people_invite_ended, by_person) == 4, "people_invite_ended.by_person is at 4");
_Static_assert(offsetof(people_invite_ended, how) == 8, "people_invite_ended.how is at 8");
_Static_assert(offsetof(people_invite_ended, why) == 9, "people_invite_ended.why is at 9");
_Static_assert(offsetof(people_invite_ended, reserved) == 10, "people_invite_ended.reserved is at 10");

_Static_assert(sizeof(people_person_sealed) == 56, "people_person_sealed is 56 bytes");
_Static_assert(offsetof(people_person_sealed, address_digest) == 0, "people_person_sealed.address_digest is at 0");
_Static_assert(offsetof(people_person_sealed, person) == 32, "people_person_sealed.person is at 32");
_Static_assert(offsetof(people_person_sealed, by_person) == 36, "people_person_sealed.by_person is at 36");
_Static_assert(offsetof(people_person_sealed, address_bytes) == 40, "people_person_sealed.address_bytes is at 40");
_Static_assert(offsetof(people_person_sealed, name_bytes) == 42, "people_person_sealed.name_bytes is at 42");
_Static_assert(offsetof(people_person_sealed, digest_key) == 44, "people_person_sealed.digest_key is at 44");
_Static_assert(offsetof(people_person_sealed, held) == 46, "people_person_sealed.held is at 46");
_Static_assert(offsetof(people_person_sealed, seal_version) == 47, "people_person_sealed.seal_version is at 47");
_Static_assert(offsetof(people_person_sealed, key_sort) == 48, "people_person_sealed.key_sort is at 48");
_Static_assert(offsetof(people_person_sealed, why) == 49, "people_person_sealed.why is at 49");
_Static_assert(offsetof(people_person_sealed, reserved) == 50, "people_person_sealed.reserved is at 50");

_Static_assert(sizeof(people_invite_sealed) == 56, "people_invite_sealed is 56 bytes");
_Static_assert(offsetof(people_invite_sealed, address_digest) == 0, "people_invite_sealed.address_digest is at 0");
_Static_assert(offsetof(people_invite_sealed, invite) == 32, "people_invite_sealed.invite is at 32");
_Static_assert(offsetof(people_invite_sealed, by_person) == 36, "people_invite_sealed.by_person is at 36");
_Static_assert(offsetof(people_invite_sealed, address_bytes) == 40, "people_invite_sealed.address_bytes is at 40");
_Static_assert(offsetof(people_invite_sealed, name_bytes) == 42, "people_invite_sealed.name_bytes is at 42");
_Static_assert(offsetof(people_invite_sealed, digest_key) == 44, "people_invite_sealed.digest_key is at 44");
_Static_assert(offsetof(people_invite_sealed, held) == 46, "people_invite_sealed.held is at 46");
_Static_assert(offsetof(people_invite_sealed, seal_version) == 47, "people_invite_sealed.seal_version is at 47");
_Static_assert(offsetof(people_invite_sealed, key_sort) == 48, "people_invite_sealed.key_sort is at 48");
_Static_assert(offsetof(people_invite_sealed, why) == 49, "people_invite_sealed.why is at 49");
_Static_assert(offsetof(people_invite_sealed, reserved) == 50, "people_invite_sealed.reserved is at 50");

_Static_assert(sizeof(people_owner) == 32, "people_owner is 32 bytes");
_Static_assert(sizeof(people_owners) == 264, "people_owners is 264 bytes");
_Static_assert(sizeof(people_person) == 512, "people_person is 512 bytes");
_Static_assert(sizeof(people_members) == 65544, "people_members is 65544 bytes");
_Static_assert(sizeof(people_team_row) == 24, "people_team_row is 24 bytes");
_Static_assert(sizeof(people_teams) == 24584, "people_teams is 24584 bytes");
_Static_assert(sizeof(people_invite) == 552, "people_invite is 552 bytes");
_Static_assert(sizeof(people_invites) == 17672, "people_invites is 17672 bytes");

extern const ev_entry people_owners_set_entry;
extern const ev_entry people_owner_accepted_entry;
extern const ev_entry people_person_added_entry;
extern const ev_entry people_person_removed_entry;
extern const ev_entry people_team_joined_entry;
extern const ev_entry people_team_left_entry;
extern const ev_entry people_invite_made_entry;
extern const ev_entry people_invite_ended_entry;
extern const ev_entry people_person_sealed_entry;
extern const ev_entry people_invite_sealed_entry;
extern const ev_catalog people_library;

#endif
