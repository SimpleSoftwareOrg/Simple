#include <stddef.h>
#include <string.h>

#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/members/catalog/members_rules.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

bool people_address_readable(people_address address) {
    uint32_t together = 0;
    for (uint32_t index = 0; index < PEOPLE_DIGEST_BYTES; index++) together |= address.digest[index];
    return together != 0u && address.digest_key != 0u;
}

bool people_address_same(people_address one, people_address other) {
    if (one.digest_key != other.digest_key || !people_address_readable(one)) return false;
    return memcmp(one.digest, other.digest, PEOPLE_DIGEST_BYTES) == 0;
}

uint32_t people_held(const people_members *members) {
    return members->count < PEOPLE_MOST ? members->count : PEOPLE_MOST;
}

const people_person *people_person_of(const people_members *members, uint32_t person) {
    uint32_t count = people_held(members);
    for (uint32_t index = 0; person != 0u && index < count; index++) {
        if (members->rows[index].person == person) return &members->rows[index];
    }
    return NULL;
}

const people_person *people_person_at(const people_members *members, people_address address) {
    uint32_t count = people_held(members);
    for (uint32_t index = 0; index < count; index++) {
        const people_person *row = &members->rows[index];
        if (people_address_same((people_address){row->address_digest, row->digest_key}, address)) return row;
    }
    return NULL;
}

uint32_t people_owner_count(const people_members *members) {
    uint32_t count = people_held(members);
    uint32_t owners = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (members->rows[index].owner != 0u) owners++;
    }
    return owners;
}

bool people_on_the_list(const people_owners *owners, people_address address) {
    uint32_t count = owners->count < PEOPLE_OWNERS_MOST ? owners->count : PEOPLE_OWNERS_MOST;
    for (uint32_t index = 0; index < count; index++) {
        if (people_address_same((people_address){owners->rows[index].address_digest, owners->digest_key}, address)) return true;
    }
    return false;
}

uint32_t people_team_rows_held(const people_teams *teams) {
    return teams->count < PEOPLE_TEAM_ROWS_MOST ? teams->count : PEOPLE_TEAM_ROWS_MOST;
}

const people_team_row *people_team_row_of(const people_teams *teams, uint32_t person, uint32_t project) {
    uint32_t count = people_team_rows_held(teams);
    for (uint32_t index = 0; index < count; index++) {
        if (teams->rows[index].person == person && teams->rows[index].project == project) return &teams->rows[index];
    }
    return NULL;
}

bool people_in_team(const people_lists *lists, uint32_t person, uint32_t project) {
    const people_person *row = people_person_of(lists->members, person);
    if (row == NULL || project == 0u) return false;
    return row->owner != 0u || people_team_row_of(lists->teams, person, project) != NULL;
}

bool people_asker_in_team(const people_lists *lists, people_asker asker, uint32_t project) {
    return asker.asker_class == ACTS_ASKER_PERSON && people_in_team(lists, asker.person, project);
}

static uint32_t teams_of(const people_teams *teams, uint32_t person) {
    uint32_t count = people_team_rows_held(teams);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (teams->rows[index].person == person) found++;
    }
    return found;
}

people_verdict people_may_join(const people_lists *lists, uint32_t person, uint32_t project) {
    if (project == 0u) return PEOPLE_NO_PROJECT;
    if (people_person_of(lists->members, person) == NULL) return PEOPLE_NOT_HERE;
    if (people_in_team(lists, person, project)) return PEOPLE_IN_TEAM_ALREADY;
    if (people_team_rows_held(lists->teams) >= PEOPLE_TEAM_ROWS_MOST) return PEOPLE_TEAMS_FULL;
    return teams_of(lists->teams, person) < PEOPLE_TEAMS_PER_PERSON ? PEOPLE_ALLOWED : PEOPLE_TEAMS_FULL;
}

people_verdict people_may_own(const people_lists *lists, uint32_t person, uint8_t how) {
    const people_person *row = people_person_of(lists->members, person);
    if (row == NULL) return PEOPLE_NOT_HERE;
    if (row->owner != 0u) return PEOPLE_OWNER_ALREADY;
    if (how != PEOPLE_BY_TOUCH && people_owner_count(lists->members) != 0u) return PEOPLE_SOMEBODY_IS_OWNER;
    if (!people_on_the_list(lists->owners, (people_address){row->address_digest, row->digest_key})) return PEOPLE_NOT_ON_THE_LIST;
    return PEOPLE_ALLOWED;
}

people_verdict people_may_remove(const people_members *members, const passkeys_keys *keys, uint32_t person) {
    const people_person *row = people_person_of(members, person);
    uint32_t count = people_held(members);
    if (row == NULL) return PEOPLE_NOT_HERE;
    if (row->owner == 0u) return PEOPLE_ALLOWED;
    for (uint32_t index = 0; index < count; index++) {
        const people_person *other = &members->rows[index];
        if (other->person != person && other->owner != 0u && passkeys_count_of(keys, other->person) > 0u) return PEOPLE_ALLOWED;
    }
    return PEOPLE_LAST_OWNER;
}
