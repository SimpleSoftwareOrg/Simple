#ifndef LIB_MOD_MEMBERS_CATALOG_MEMBERS_CATALOG_H
#define LIB_MOD_MEMBERS_CATALOG_MEMBERS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { PEOPLE_ADDRESS_MOST = 64, PEOPLE_NAME_MOST = 64, PEOPLE_DIGEST_BYTES = 32 };

enum { PEOPLE_OWNERS_MOST = 8, PEOPLE_MOST = 128, PEOPLE_INVITES_MOST = 32 };

enum { PEOPLE_TEAM_ROWS_MOST = 1024, PEOPLE_TEAMS_PER_PERSON = 32 };

enum { PEOPLE_OWNERS_BYTES_MOST = PEOPLE_OWNERS_MOST * PEOPLE_ADDRESS_MOST };

enum { PEOPLE_BY_CODE = 1, PEOPLE_BY_TOUCH = 2 };

enum { PEOPLE_TAKEN_OUT = 1, PEOPLE_LEFT = 2 };

enum { PEOPLE_TEAM_TAKEN_OUT = 1, PEOPLE_TEAM_WENT = 2, PEOPLE_TEAM_REMOVED = 3 };

enum { PEOPLE_INVITE_USED = 1, PEOPLE_INVITE_WITHDRAWN = 2, PEOPLE_INVITE_LATE = 3 };

typedef struct people_address {
    char text[PEOPLE_ADDRESS_MOST];
} people_address;

typedef struct people_owners_set {
    uint8_t count;
    uint8_t reserved[3];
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
    uint16_t address_bytes;
    uint16_t name_bytes;
    uint8_t reserved[4];
} people_invite_made;

typedef struct people_invite_ended {
    uint32_t invite;
    uint8_t how;
    uint8_t reserved[3];
} people_invite_ended;

typedef struct people_person {
    uint32_t person;
    uint8_t owner;
    uint8_t address_bytes;
    uint8_t name_bytes;
    uint8_t reserved;
    char address[PEOPLE_ADDRESS_MOST];
    char name[PEOPLE_NAME_MOST];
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
    uint8_t code_digest[PEOPLE_DIGEST_BYTES];
    uint8_t address_bytes;
    uint8_t name_bytes;
    uint8_t reserved[6];
    char address[PEOPLE_ADDRESS_MOST];
    char name[PEOPLE_NAME_MOST];
} people_invite;

typedef struct people_invites {
    uint32_t count;
    uint32_t last;
    people_invite rows[PEOPLE_INVITES_MOST];
} people_invites;

_Static_assert(sizeof(people_owners_set) == 8, "people_owners_set is 8 bytes");
_Static_assert(offsetof(people_owners_set, count) == 0, "people_owners_set.count is at 0");
_Static_assert(offsetof(people_owners_set, reserved) == 1, "people_owners_set.reserved is at 1");
_Static_assert(offsetof(people_owners_set, bytes) == 4, "people_owners_set.bytes is at 4");

_Static_assert(sizeof(people_owner_accepted) == 16, "people_owner_accepted is 16 bytes");
_Static_assert(offsetof(people_owner_accepted, act) == 0, "people_owner_accepted.act is at 0");
_Static_assert(offsetof(people_owner_accepted, person) == 8, "people_owner_accepted.person is at 8");
_Static_assert(offsetof(people_owner_accepted, how) == 12, "people_owner_accepted.how is at 12");
_Static_assert(offsetof(people_owner_accepted, reserved) == 13, "people_owner_accepted.reserved is at 13");

_Static_assert(sizeof(people_person_added) == 24, "people_person_added is 24 bytes");
_Static_assert(offsetof(people_person_added, act) == 0, "people_person_added.act is at 0");
_Static_assert(offsetof(people_person_added, person) == 8, "people_person_added.person is at 8");
_Static_assert(offsetof(people_person_added, by_person) == 12, "people_person_added.by_person is at 12");
_Static_assert(offsetof(people_person_added, invite) == 16, "people_person_added.invite is at 16");
_Static_assert(offsetof(people_person_added, address_bytes) == 20, "people_person_added.address_bytes is at 20");
_Static_assert(offsetof(people_person_added, name_bytes) == 22, "people_person_added.name_bytes is at 22");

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

_Static_assert(sizeof(people_invite_made) == 56, "people_invite_made is 56 bytes");
_Static_assert(offsetof(people_invite_made, until_us) == 0, "people_invite_made.until_us is at 0");
_Static_assert(offsetof(people_invite_made, invite) == 8, "people_invite_made.invite is at 8");
_Static_assert(offsetof(people_invite_made, by_person) == 12, "people_invite_made.by_person is at 12");
_Static_assert(offsetof(people_invite_made, code_digest) == 16, "people_invite_made.code_digest is at 16");
_Static_assert(offsetof(people_invite_made, address_bytes) == 48, "people_invite_made.address_bytes is at 48");
_Static_assert(offsetof(people_invite_made, name_bytes) == 50, "people_invite_made.name_bytes is at 50");
_Static_assert(offsetof(people_invite_made, reserved) == 52, "people_invite_made.reserved is at 52");

_Static_assert(sizeof(people_invite_ended) == 8, "people_invite_ended is 8 bytes");
_Static_assert(offsetof(people_invite_ended, invite) == 0, "people_invite_ended.invite is at 0");
_Static_assert(offsetof(people_invite_ended, how) == 4, "people_invite_ended.how is at 4");
_Static_assert(offsetof(people_invite_ended, reserved) == 5, "people_invite_ended.reserved is at 5");

_Static_assert(sizeof(people_address) == 64, "people_address is 64 bytes");
_Static_assert(sizeof(people_person) == 136, "people_person is 136 bytes");
_Static_assert(sizeof(people_members) == 17416, "people_members is 17416 bytes");
_Static_assert(sizeof(people_team_row) == 24, "people_team_row is 24 bytes");
_Static_assert(sizeof(people_teams) == 24584, "people_teams is 24584 bytes");
_Static_assert(sizeof(people_invite) == 184, "people_invite is 184 bytes");
_Static_assert(sizeof(people_invites) == 5896, "people_invites is 5896 bytes");

extern const ev_entry people_owners_set_entry;
extern const ev_entry people_owner_accepted_entry;
extern const ev_entry people_person_added_entry;
extern const ev_entry people_person_removed_entry;
extern const ev_entry people_team_joined_entry;
extern const ev_entry people_team_left_entry;
extern const ev_entry people_invite_made_entry;
extern const ev_entry people_invite_ended_entry;
extern const ev_catalog people_library;

#endif
