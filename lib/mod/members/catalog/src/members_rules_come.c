#include <stddef.h>

#include "lib/base/core/units.h"
#include "lib/mod/members/catalog/members_rules.h"

static const int64_t invite_us = (int64_t)PEOPLE_INVITE_DAYS * CORE_SECONDS_PER_DAY * CORE_MICROS_PER_SECOND;

typedef struct change {
    people_address before;
    people_address after;
    uint32_t by_person;
    uint8_t why;
} change;

uint32_t people_invites_held(const people_invites *invites) {
    return invites->count < PEOPLE_INVITES_MOST ? invites->count : PEOPLE_INVITES_MOST;
}

const people_invite *people_invite_of(const people_invites *invites, uint32_t invite) {
    uint32_t count = people_invites_held(invites);
    for (uint32_t index = 0; invite != 0u && index < count; index++) {
        if (invites->rows[index].invite == invite) return &invites->rows[index];
    }
    return NULL;
}

static people_address address_of(const people_invite *row) {
    return (people_address){row->address_digest, row->digest_key};
}

const people_invite *people_invite_at(const people_invites *invites, people_address address) {
    uint32_t count = people_invites_held(invites);
    for (uint32_t index = 0; index < count; index++) {
        if (people_address_same(address_of(&invites->rows[index]), address)) return &invites->rows[index];
    }
    return NULL;
}

bool people_invite_good(const people_invite *invite, int64_t now_us) {
    return now_us != INT64_MIN && now_us < invite->until_us;
}

int64_t people_invite_end(int64_t asked_us, int64_t made_us) {
    int64_t latest_us = made_us > INT64_MAX - invite_us ? INT64_MAX : made_us + invite_us;
    return asked_us < latest_us ? asked_us : latest_us;
}

people_verdict people_room_for(const people_members *members, const people_person_added *event) {
    people_address address = {event->address_digest, event->digest_key};
    if (event->person <= members->last) return PEOPLE_NUMBER_USED;
    if (!people_address_readable(address)) return PEOPLE_ADDRESS_UNREADABLE;
    if (people_person_at(members, address) != NULL) return PEOPLE_HERE_ALREADY;
    if (event->invite == 0u && people_owner_count(members) != 0u) return PEOPLE_SOMEBODY_IS_OWNER;
    return members->count < PEOPLE_MOST ? PEOPLE_ALLOWED : PEOPLE_ALL_FULL;
}

people_verdict people_may_come(const people_lists *lists, const people_person_added *event, int64_t now_us) {
    people_address address = {event->address_digest, event->digest_key};
    const people_invite *invite = people_invite_of(lists->invites, event->invite);
    people_verdict room = people_room_for(lists->members, event);
    if (room != PEOPLE_ALLOWED) return room;
    if (event->invite == 0u) return people_on_the_list(lists->owners, address) ? PEOPLE_ALLOWED : PEOPLE_NOT_ON_THE_LIST;
    if (invite == NULL || !people_address_same(address_of(invite), address)) return PEOPLE_NO_INVITATION;
    return people_invite_good(invite, now_us) ? PEOPLE_ALLOWED : PEOPLE_INVITATION_OVER;
}

static uint32_t others_open(const people_invites *invites, people_address address, int64_t now_us) {
    uint32_t count = people_invites_held(invites);
    uint32_t open = 0;
    for (uint32_t index = 0; index < count; index++) {
        const people_invite *row = &invites->rows[index];
        if (people_invite_good(row, now_us) && !people_address_same(address_of(row), address)) open++;
    }
    return open;
}

people_verdict people_room_for_invite(const people_invites *invites, const people_invite_made *event, int64_t now_us) {
    people_address address = {event->address_digest, event->digest_key};
    if (event->invite <= invites->last) return PEOPLE_NUMBER_USED;
    if (!people_address_readable(address)) return PEOPLE_ADDRESS_UNREADABLE;
    if (now_us == INT64_MIN || people_invite_end(event->until_us, now_us) <= now_us) return PEOPLE_INVITATION_OVER;
    return others_open(invites, address, now_us) < PEOPLE_INVITES_MOST ? PEOPLE_ALLOWED : PEOPLE_ALL_FULL;
}

people_verdict people_may_invite(const people_lists *lists, const people_invite_made *event, int64_t now_us) {
    const people_person *inviter = people_person_of(lists->members, event->by_person);
    if (inviter == NULL || inviter->owner == 0u) return PEOPLE_NOT_AN_OWNER;
    if (people_person_at(lists->members, (people_address){event->address_digest, event->digest_key}) != NULL) return PEOPLE_HERE_ALREADY;
    return people_room_for_invite(lists->invites, event, now_us);
}

static people_verdict change_sound(const change *wanted) {
    bool same_key = wanted->after.digest_key == wanted->before.digest_key;
    if (!people_address_readable(wanted->after) || wanted->after.digest_key < wanted->before.digest_key) return PEOPLE_ADDRESS_UNREADABLE;
    if (wanted->why == PEOPLE_NEW_TEXT) return wanted->by_person == 0u ? PEOPLE_NOBODY_CHANGED_IT : PEOPLE_ALLOWED;
    if (same_key) return people_address_same(wanted->before, wanted->after) ? PEOPLE_ALLOWED : PEOPLE_NOT_THE_SAME_TEXT;
    return wanted->why == PEOPLE_NEW_DIGEST_KEY ? PEOPLE_ALLOWED : PEOPLE_NOT_THE_SAME_TEXT;
}

static bool is_owner(const people_members *members, uint32_t person) {
    const people_person *row = people_person_of(members, person);
    return row != NULL && row->owner != 0u;
}

static bool may_change(const people_members *members, const people_person_sealed *event) {
    return event->by_person == event->person || is_owner(members, event->by_person);
}

people_verdict people_may_seal(const people_members *members, const people_person_sealed *event) {
    const people_person *row = people_person_of(members, event->person);
    people_address after = {event->address_digest, event->digest_key};
    change wanted = {.after = after, .by_person = event->by_person, .why = event->why};
    people_verdict sound;
    if (row == NULL) return PEOPLE_NOT_HERE;
    wanted.before = (people_address){row->address_digest, row->digest_key};
    sound = change_sound(&wanted);
    if (sound != PEOPLE_ALLOWED) return sound;
    if (event->why == PEOPLE_NEW_TEXT && !may_change(members, event)) return PEOPLE_NOT_AN_OWNER;
    row = people_person_at(members, after);
    return row == NULL || row->person == event->person ? PEOPLE_ALLOWED : PEOPLE_HERE_ALREADY;
}

people_verdict people_change_fits_invite(const people_invites *invites, const people_invite_sealed *event) {
    const people_invite *row = people_invite_of(invites, event->invite);
    people_address after = {event->address_digest, event->digest_key};
    change wanted = {.after = after, .by_person = event->by_person, .why = event->why};
    people_verdict sound;
    if (row == NULL) return PEOPLE_NO_INVITATION;
    wanted.before = address_of(row);
    sound = change_sound(&wanted);
    if (sound != PEOPLE_ALLOWED) return sound;
    row = people_invite_at(invites, after);
    return row == NULL || row->invite == event->invite ? PEOPLE_ALLOWED : PEOPLE_HERE_ALREADY;
}

people_verdict people_may_seal_invite(const people_lists *lists, const people_invite_sealed *event) {
    people_verdict fits = people_change_fits_invite(lists->invites, event);
    if (fits != PEOPLE_ALLOWED || event->why != PEOPLE_NEW_TEXT) return fits;
    return is_owner(lists->members, event->by_person) ? PEOPLE_ALLOWED : PEOPLE_NOT_AN_OWNER;
}
