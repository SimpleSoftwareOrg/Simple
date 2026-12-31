#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/edge/dooradd/src/dooradd_internal.h"
#include "lib/fmt/sha256/sha256.h"

enum { FIELD_ADDRESS = 0, FIELD_NAME, FIELDS };

_Static_assert(PEOPLE_DIGEST_BYTES == SHA256_BYTES, "an invitation is found by the SHA-256 of its code");

static const people_invite *still_good(const dooradd_job *job, const people_invite *row) {
    if (row == NULL || !people_invite_good(row, job->request->now_us)) {
        return NULL;
    }
    return dooradd_used(&job->memory->given, DOORADD_USED_INVITE, row->invite) ? NULL : row;
}

const people_invite *dooradd_invite_with(const dooradd_job *job, const uint8_t digest[PEOPLE_DIGEST_BYTES]) {
    const people_invites *invites = job->setup->invites;
    for (uint32_t index = 0; index < people_invites_held(invites); index++) {
        const people_invite *row = &invites->rows[index];
        if (memcmp(row->code_digest, digest, sizeof row->code_digest) == 0) {
            return still_good(job, row);
        }
    }
    return NULL;
}

const people_invite *dooradd_invite_still(const dooradd_job *job, uint32_t invite) {
    return still_good(job, people_invite_of(job->setup->invites, invite));
}

bool dooradd_invite_opened(const dooradd_job *job) {
    const people_invite *row = job->invite;
    dooradd_parts *parts = &job->memory->parts;
    personseal_label label = {.key_number = row->invite, .key_sort = PERSONSEAL_OF_INVITATION,
                              .key_version = row->seal_version, .text_sort = PERSONSEAL_ADDRESS};
    if (row->held != PEOPLE_SEALED || row->address_bytes > sizeof row->address || row->name_bytes > sizeof row->name) {
        return false;
    }
    if (!dooradd_opened(job, &label, (core_str_t){row->address, row->address_bytes}, &parts->address) ||
        parts->address.size == 0) {
        return false;
    }
    label.text_sort = PERSONSEAL_NAME;
    return dooradd_opened(job, &label, (core_str_t){row->name, row->name_bytes}, &parts->person_name);
}

static people_invite_made invite_event(const dooradd_job *job) {
    people_address address = dooradd_mark(job);
    people_invite_made event = {.until_us = people_invite_end(INT64_MAX, job->request->now_us),
                                .invite = dooradd_next(job->setup->invites->last, job->memory->given.invite),
                                .by_person = job->request->person,
                                .digest_key = address.digest_key,
                                .held = PEOPLE_SEALED,
                                .key_sort = PEOPLE_KEY_OF_INVITATION};
    memcpy(event.code_digest, job->memory->now.digest, sizeof event.code_digest);
    memcpy(event.address_digest, address.digest, sizeof event.address_digest);
    return event;
}

static uint16_t invite_allowed(const dooradd_job *job, const people_invite_made *event) {
    people_lists lists = dooradd_lists(job->setup);
    if (dooradd_person_marked(job) != NULL) {
        return DOORTALK_CHANGED;
    }
    switch (people_may_invite(&lists, event, job->request->now_us)) {
    case PEOPLE_ALLOWED:
        return DOORTALK_GOOD;
    case PEOPLE_ALL_FULL:
        return DOORTALK_TOO_MANY;
    default:
        return DOORTALK_NOT_NOW;
    }
}

static bool invite_sealed(dooradd_job *job, people_invite_made *event, core_str_t address, core_str_t name) {
    dooradd_parts *parts = &job->memory->parts;
    personseal_label label = {
        .key_number = event->invite, .key_sort = PERSONSEAL_OF_INVITATION, .text_sort = PERSONSEAL_ADDRESS};
    if (!dooradd_sealed(job, &label, address, &parts->sealed_address)) {
        return false;
    }
    event->seal_version = label.key_version;
    label.text_sort = PERSONSEAL_NAME;
    if (parts->sealed_address.size > PEOPLE_ADDRESS_HELD_MOST || !core_narrow_u16(parts->sealed_address.size, &event->address_bytes)) {
        return false;
    }
    if (!dooradd_sealed(job, &label, name, &parts->sealed_name) || label.key_version != event->seal_version) {
        return false;
    }
    return parts->sealed_name.size <= PEOPLE_NAME_HELD_MOST && core_narrow_u16(parts->sealed_name.size, &event->name_bytes);
}

static void invite_write(dooradd_job *job, const people_invite_made *event) {
    doortalk_result *result = &job->memory->result;
    const dooradd_parts *parts = &job->memory->parts;
    job->memory->given.invite = event->invite;
    doortalk_say(result, &people_invite_made_entry, event);
    doortalk_say_more(result, dooradd_str(&parts->sealed_address));
    doortalk_say_more(result, dooradd_str(&parts->sealed_name));
    dooradd_answer_link(job);
}

static void invite_checked(dooradd_job *job, core_str_t address, core_str_t name) {
    doortalk_result *result = &job->memory->result;
    people_invite_made event;
    uint16_t status;
    if (!dooradd_address_whole(address) || name.len > PEOPLE_NAME_MOST) {
        doortalk_answer(result, DOORTALK_NOT_ACCEPTED);
        return;
    }
    if (!dooradd_marked(job, address) || !sha256_of(job->request->random, DOORTALK_RANDOM_BYTES, job->memory->now.digest)) {
        return;
    }
    event = invite_event(job);
    status = invite_allowed(job, &event);
    if (status != DOORTALK_GOOD) {
        doortalk_answer(result, status);
    } else if (invite_sealed(job, &event, address, name)) {
        invite_write(job, &event);
    }
}

static bool may_invite(dooradd_job *job) {
    doortalk_result *result = &job->memory->result;
    if (job->request->person == 0u) {
        doortalk_answer(result, DOORTALK_NOT_SIGNED_IN);
        return false;
    }
    job->member = people_person_of(job->setup->members, job->request->person);
    if (job->member == NULL || job->member->owner == 0u) {
        doortalk_answer_text(result, DOORTALK_MAY_NOT, core_str_from_cstr("Only an owner can invite somebody."));
        return false;
    }
    return true;
}

void dooradd_invite(const dooradd_setup *setup, const doortalk_request *request, dooradd_memory *memory) {
    dooradd_job job = {.setup = setup, .request = request, .memory = memory};
    doortalk_field rows[FIELDS] = {{.name = core_str_from_cstr("address")}, {.name = core_str_from_cstr("name")}};
    doortalk_fields fields = {rows, FIELDS};
    if (!dooradd_job_open(&job) || !may_invite(&job)) {
        return;
    }
    if (doortalk_read(request->body, &fields, &memory->work)) {
        invite_checked(&job, core_str_trim(rows[FIELD_ADDRESS].value), core_str_trim(rows[FIELD_NAME].value));
    } else {
        doortalk_answer(&memory->result, DOORTALK_NOT_ACCEPTED);
    }
    dooradd_job_close(&job);
}
