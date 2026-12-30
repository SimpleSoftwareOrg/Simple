#ifndef LIB_MOD_MEMBERS_CATALOG_MEMBERS_RULES_H
#define LIB_MOD_MEMBERS_CATALOG_MEMBERS_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"

enum { PEOPLE_INVITE_DAYS = 7 };

typedef enum people_verdict {
    PEOPLE_ALLOWED = 0,
    PEOPLE_NOT_HERE,
    PEOPLE_HERE_ALREADY,
    PEOPLE_NUMBER_USED,
    PEOPLE_ADDRESS_UNREADABLE,
    PEOPLE_ALL_FULL,
    PEOPLE_NOT_AN_OWNER,
    PEOPLE_NOT_ON_THE_LIST,
    PEOPLE_OWNER_ALREADY,
    PEOPLE_SOMEBODY_IS_OWNER,
    PEOPLE_LAST_OWNER,
    PEOPLE_NO_INVITATION,
    PEOPLE_INVITATION_OVER,
    PEOPLE_IN_TEAM_ALREADY,
    PEOPLE_TEAMS_FULL,
    PEOPLE_NO_PROJECT,
    PEOPLE_NOT_THE_SAME_TEXT,
    PEOPLE_NOBODY_CHANGED_IT
} people_verdict;

typedef struct people_lists {
    const people_members *members;
    const people_teams *teams;
    const people_invites *invites;
    const people_owners *owners;
} people_lists;

typedef struct people_address {
    const uint8_t *digest;
    uint16_t digest_key;
} people_address;

typedef struct people_asker {
    uint32_t person;
    uint8_t asker_class;
} people_asker;

__attribute__((warn_unused_result)) bool people_address_readable(people_address address);
__attribute__((warn_unused_result)) bool people_address_same(people_address one, people_address other);

__attribute__((warn_unused_result)) uint32_t people_held(const people_members *members);
__attribute__((warn_unused_result)) const people_person *people_person_of(const people_members *members, uint32_t person);
__attribute__((warn_unused_result)) const people_person *people_person_at(const people_members *members, people_address address);
__attribute__((warn_unused_result)) uint32_t people_owner_count(const people_members *members);
__attribute__((warn_unused_result)) bool people_on_the_list(const people_owners *owners, people_address address);

__attribute__((warn_unused_result)) uint32_t people_team_rows_held(const people_teams *teams);
__attribute__((warn_unused_result)) const people_team_row *people_team_row_of(const people_teams *teams, uint32_t person, uint32_t project);
__attribute__((warn_unused_result)) bool people_in_team(const people_lists *lists, uint32_t person, uint32_t project);
__attribute__((warn_unused_result)) bool people_asker_in_team(const people_lists *lists, people_asker asker, uint32_t project);

__attribute__((warn_unused_result)) uint32_t people_invites_held(const people_invites *invites);
__attribute__((warn_unused_result)) const people_invite *people_invite_of(const people_invites *invites, uint32_t invite);
__attribute__((warn_unused_result)) const people_invite *people_invite_at(const people_invites *invites, people_address address);
__attribute__((warn_unused_result)) bool people_invite_good(const people_invite *invite, int64_t now_us);
__attribute__((warn_unused_result)) int64_t people_invite_end(int64_t asked_us, int64_t made_us);

__attribute__((warn_unused_result)) people_verdict people_room_for(const people_members *members, const people_person_added *event);
__attribute__((warn_unused_result)) people_verdict people_may_come(const people_lists *lists, const people_person_added *event, int64_t now_us);
__attribute__((warn_unused_result)) people_verdict people_may_own(const people_lists *lists, uint32_t person, uint8_t how);
__attribute__((warn_unused_result)) people_verdict people_may_remove(const people_members *members, const passkeys_keys *keys, uint32_t person);
__attribute__((warn_unused_result)) people_verdict people_may_join(const people_lists *lists, uint32_t person, uint32_t project);
__attribute__((warn_unused_result)) people_verdict people_room_for_invite(const people_invites *invites, const people_invite_made *event, int64_t now_us);
__attribute__((warn_unused_result)) people_verdict people_may_invite(const people_lists *lists, const people_invite_made *event, int64_t now_us);
__attribute__((warn_unused_result)) people_verdict people_may_seal(const people_members *members, const people_person_sealed *event);
__attribute__((warn_unused_result)) people_verdict people_change_fits_invite(const people_invites *invites, const people_invite_sealed *event);
__attribute__((warn_unused_result)) people_verdict people_may_seal_invite(const people_lists *lists, const people_invite_sealed *event);

#endif
