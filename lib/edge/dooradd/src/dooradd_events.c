#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/edge/dooradd/src/dooradd_internal.h"
#include "lib/mod/members/catalog/members_rules.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

static doortalk_session session_of(const dooradd_job *job) {
    return (doortalk_session){.numbers = job->setup->numbers,
                              .sessions = job->setup->sessions,
                              .random = job->request->random,
                              .now_us = job->request->now_us,
                              .person = job->row.number,
                              .key = job->key};
}

static people_person_added person_event(const dooradd_job *job) {
    const dooradd_parts *parts = &job->memory->parts;
    people_address address = dooradd_mark(job);
    people_person_added event = {.person = job->row.number,
                                 .by_person = job->invite == NULL ? 0u : job->invite->by_person,
                                 .invite = job->invite == NULL ? 0u : job->invite->invite,
                                 .address_bytes = core_at_most_u16(parts->sealed_address.size, PEOPLE_ADDRESS_HELD_MOST),
                                 .name_bytes = core_at_most_u16(parts->sealed_name.size, PEOPLE_NAME_HELD_MOST),
                                 .digest_key = address.digest_key,
                                 .held = PEOPLE_SEALED,
                                 .seal_version = job->version,
                                 .key_sort = PEOPLE_KEY_OF_PERSON};
    memcpy(event.address_digest, address.digest, sizeof event.address_digest);
    return event;
}

static uint16_t new_may_come(const dooradd_job *job) {
    people_person_added event = person_event(job);
    people_lists lists = dooradd_lists(job->setup);
    if (event.person == 0u) {
        return DOORTALK_NOT_NOW;
    }
    if (event.person <= job->memory->given.person_added) {
        return DOORTALK_CHANGED;
    }
    switch (people_may_come(&lists, &event, job->request->now_us)) {
    case PEOPLE_ALLOWED:
        return DOORTALK_GOOD;
    case PEOPLE_NUMBER_USED:
        return DOORTALK_CHANGED;
    case PEOPLE_ALL_FULL:
        return DOORTALK_NOT_NOW;
    default:
        return DOORTALK_NOT_ACCEPTED;
    }
}

static bool member_may(const dooradd_job *job) {
    people_lists lists = dooradd_lists(job->setup);
    bool owner = job->member->owner != 0u;
    switch (job->row.purpose) {
    case PASSKEYS_BY_TOUCH:
        return true;
    case PASSKEYS_BY_RESCUE:
        return owner;
    case PASSKEYS_BY_CODE:
        return owner || people_may_own(&lists, job->row.number, PEOPLE_BY_CODE) == PEOPLE_ALLOWED;
    default:
        return false;
    }
}

uint16_t dooradd_may_come(const dooradd_job *job) {
    bool fresh = job->row.fresh != 0u;
    if (fresh != (job->member == NULL)) {
        return DOORTALK_NOT_ACCEPTED;
    }
    if (fresh) {
        return new_may_come(job);
    }
    return job->member->person == job->row.number && member_may(job) ? DOORTALK_GOOD : DOORTALK_NOT_ACCEPTED;
}

static uint16_t key_allowed(const dooradd_job *job) {
    const passkeys_keys *keys = job->setup->keys;
    const passkeycheck_passkey *made = &job->memory->now.made;
    passkeys_id key_id = {made->key_id, made->id_size};
    bool makes_place = job->row.purpose == PASSKEYS_BY_RESCUE && passkeys_count_of(keys, job->row.number) > 0u;
    switch (passkeys_may_add(keys, job->row.number, key_id)) {
    case PASSKEYS_ALLOWED:
        return DOORTALK_GOOD;
    case PASSKEYS_PERSON_FULL:
        return makes_place ? DOORTALK_GOOD : DOORTALK_NOT_ACCEPTED;
    case PASSKEYS_ALL_FULL:
        return makes_place ? DOORTALK_GOOD : DOORTALK_NOT_NOW;
    default:
        return DOORTALK_NOT_ACCEPTED;
    }
}

static bool person_sealed(dooradd_job *job) {
    dooradd_parts *parts = &job->memory->parts;
    personseal_label label = {.key_number = job->row.number, .key_sort = PERSONSEAL_OF_PERSON, .text_sort = PERSONSEAL_ADDRESS};
    if (!dooradd_sealed(job, &label, dooradd_str(&parts->address), &parts->sealed_address)) {
        return false;
    }
    job->version = label.key_version;
    label.text_sort = PERSONSEAL_NAME;
    return dooradd_sealed(job, &label, dooradd_str(&parts->person_name), &parts->sealed_name) &&
           label.key_version == job->version;
}

static bool key_name_sealed(dooradd_job *job) {
    dooradd_parts *parts = &job->memory->parts;
    personseal_label label = {
        .key_number = job->row.number, .key_sort = PERSONSEAL_OF_PERSON, .text_sort = PERSONSEAL_PASSKEY_NAME};
    bool sealed = dooradd_sealed(job, &label, parts->name, &parts->sealed_key_name);
    job->key_version = label.key_version;
    return sealed;
}

bool dooradd_events_ready(dooradd_job *job) {
    doortalk_session session = session_of(job);
    uint16_t status = key_allowed(job);
    if (status != DOORTALK_GOOD) {
        doortalk_answer(&job->memory->result, status);
        return false;
    }
    if (job->row.purpose != PASSKEYS_BY_TOUCH && !doortalk_session_may(&session)) {
        return false;
    }
    if ((job->member == NULL && !person_sealed(job)) || !key_name_sealed(job)) {
        return false;
    }
    job->key = dooradd_next(job->setup->keys->last, job->memory->given.key);
    return job->key != 0u;
}

static void say_person(dooradd_job *job) {
    doortalk_result *result = &job->memory->result;
    const dooradd_parts *parts = &job->memory->parts;
    people_person_added event;
    if (job->member != NULL) {
        return;
    }
    event = person_event(job);
    job->memory->given.person_added = event.person;
    doortalk_say(result, &people_person_added_entry, &event);
    doortalk_say_more(result, dooradd_str(&parts->sealed_address));
    doortalk_say_more(result, dooradd_str(&parts->sealed_name));
}

static void say_owner(dooradd_job *job) {
    people_owner_accepted event = {.person = job->row.number, .how = PEOPLE_BY_CODE};
    if (job->row.purpose == PASSKEYS_BY_CODE && (job->member == NULL || job->member->owner == 0u)) {
        doortalk_say(&job->memory->result, &people_owner_accepted_entry, &event);
    }
}

static void say_removed(dooradd_job *job) {
    const passkeys_keys *keys = job->setup->keys;
    uint32_t count = job->row.purpose == PASSKEYS_BY_RESCUE ? passkeys_keys_held(keys) : 0u;
    for (uint32_t index = 0; index < count; index++) {
        const passkeys_key *key = &keys->rows[index];
        passkeys_removed event = {.key = key->key,
                                  .person = key->person,
                                  .by_person = key->person,
                                  .why = PASSKEYS_REMOVED_BY_RESCUE};
        if (key->person == job->row.number) {
            doortalk_say(&job->memory->result, &passkeys_removed_entry, &event);
        }
    }
}

static passkeys_added key_event(const dooradd_job *job) {
    const passkeycheck_passkey *made = &job->memory->now.made;
    passkeys_added event = {.act = job->act == NULL ? 0u : job->act->act,
                            .key = job->key,
                            .person = job->row.number,
                            .counter = made->counter,
                            .id_bytes = made->id_size,
                            .name_bytes = core_at_most_u16(job->memory->parts.sealed_key_name.size, PASSKEYS_NAME_HELD_MOST),
                            .how = job->row.purpose,
                            .flags = made->flags,
                            .name_held = PASSKEYS_SEALED,
                            .seal_version = job->key_version};
    memcpy(event.point_x, made->key.x, sizeof event.point_x);
    memcpy(event.point_y, made->key.y, sizeof event.point_y);
    return event;
}

static void say_key(dooradd_job *job) {
    doortalk_result *result = &job->memory->result;
    const passkeycheck_passkey *made = &job->memory->now.made;
    passkeys_added event = key_event(job);
    job->memory->given.key = job->key;
    doortalk_say(result, &passkeys_added_entry, &event);
    doortalk_say_more(result, (core_str_t){(const char *)made->key_id, made->id_size});
    doortalk_say_more(result, dooradd_str(&job->memory->parts.sealed_key_name));
}

static void say_act_done(dooradd_job *job) {
    acts_ended event = {.act = job->act->act,
                        .reference = job->act->reference,
                        .by_person = job->row.number,
                        .how = ACTS_DONE,
                        .asking_part = job->act->asking_part};
    doortalk_say(&job->memory->result, &acts_ended_entry, &event);
    dooradd_use(job, DOORADD_USED_ACT, job->act->act);
}

static void ways_ended(dooradd_job *job) {
    if (job->invite != NULL) {
        dooradd_use(job, DOORADD_USED_INVITE, job->invite->invite);
        return;
    }
    if (job->row.purpose == PASSKEYS_BY_CODE) {
        job->memory->given.owner_made = true;
    }
    dooradd_code_end(job->memory);
}

void dooradd_events_write(dooradd_job *job) {
    doortalk_result *result = &job->memory->result;
    doortalk_session session = session_of(job);
    doortalk_answer(result, DOORTALK_GOOD);
    say_person(job);
    say_owner(job);
    say_removed(job);
    say_key(job);
    if (job->act != NULL) {
        say_act_done(job);
        return;
    }
    ways_ended(job);
    doortalk_session_open(&session, result);
}
