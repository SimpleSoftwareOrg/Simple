#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/edge/dooradd/src/dooradd_internal.h"
#include "lib/fmt/passkeydata/passkeydata.h"

enum { FIELD_ID = 0, FIELD_CLIENT, FIELD_DEVICE, FIELD_NAME, FIELDS };

static bool parts_read(dooradd_memory *memory, core_str_t body) {
    dooradd_parts *parts = &memory->parts;
    doortalk_field rows[FIELDS] = {{.name = core_str_from_cstr("id")},
                                   {.name = core_str_from_cstr("clientData")},
                                   {.name = core_str_from_cstr("authData")},
                                   {.name = core_str_from_cstr("name")}};
    doortalk_fields fields = {rows, FIELDS};
    if (!doortalk_read(body, &fields, &memory->work)) {
        return false;
    }
    parts->name = rows[FIELD_NAME].value;
    return doortalk_bytes(rows[FIELD_ID].value, parts->key_id, sizeof parts->key_id, &parts->key_id_bytes) &&
           doortalk_bytes(rows[FIELD_CLIENT].value, parts->client, sizeof parts->client, &parts->client_bytes) &&
           doortalk_bytes(rows[FIELD_DEVICE].value, parts->device, sizeof parts->device, &parts->device_bytes) &&
           parts->client_bytes > 0 && parts->device_bytes > 0 && parts->name.len > 0 &&
           parts->name.len <= PASSKEYS_NAME_MOST;
}

static bool row_taken(dooradd_job *job) {
    dooradd_memory *memory = job->memory;
    char *scratch = memory->work.check.scratch;
    uint8_t challenge[PASSKEYCHECK_CHALLENGE_BYTES] = {0};
    doortalk_ticket ticket = {job->request->browser, challenge, job->request->now_us};
    core_str_t text = {(const char *)memory->parts.client, memory->parts.client_bytes};
    passkeydata_client client;
    size_t size = 0;
    if (passkeydata_client_read(text, scratch, sizeof memory->work.check.scratch, &client) != PASSKEYDATA_OK) {
        return false;
    }
    return doortalk_bytes(client.challenge, challenge, sizeof challenge, &size) && size == sizeof challenge &&
           job->request->browser != NULL && doortalk_open_take(&memory->table, &ticket, &job->row);
}

static bool device_checked(dooradd_job *job) {
    const dooradd_parts *parts = &job->memory->parts;
    passkeycheck_passkey *made = &job->memory->now.made;
    passkeycheck_question question = {job->setup->address, job->setup->origin, job->row.challenge, NULL};
    passkeycheck_answer answer = {.client = {(const char *)parts->client, parts->client_bytes},
                                  .device = {parts->device, parts->device_bytes}};
    if (passkeycheck_new(&question, &answer, &job->memory->work.check, made) != PASSKEYCHECK_OK) {
        return false;
    }
    return made->id_size == parts->key_id_bytes && memcmp(made->key_id, parts->key_id, parts->key_id_bytes) == 0;
}

static bool code_holds(dooradd_job *job) {
    return dooradd_code_still(job) && job->memory->code.number == job->row.act;
}

static bool way_holds(dooradd_job *job) {
    switch (job->row.purpose) {
    case PASSKEYS_BY_CODE:
    case PASSKEYS_BY_RESCUE:
        return code_holds(job);
    case PASSKEYS_BY_INVITE: {
        uint32_t invite_id = 0;
        if (!core_narrow_u32(job->row.act, &invite_id)) {
            return false;
        }
        job->invite = dooradd_invite_still(job, invite_id);
        return job->invite != NULL;
    }
    case PASSKEYS_BY_TOUCH:
        job->act = dooradd_second_still(job, job->row.act);
        return job->act != NULL;
    default:
        return false;
    }
}

static bool address_known(dooradd_job *job) {
    dooradd_parts *parts = &job->memory->parts;
    if (job->invite == NULL) {
        parts->address = job->memory->code.address;
    } else if (!dooradd_invite_opened(job)) {
        return false;
    }
    return dooradd_marked(job, dooradd_str(&parts->address));
}

static uint16_t person_checked(dooradd_job *job) {
    if (job->act != NULL) {
        job->member = people_person_of(job->setup->members, job->row.number);
        return dooradd_may_come(job);
    }
    if (!address_known(job)) {
        return DOORTALK_NOT_NOW;
    }
    if (memcmp(job->row.note, dooradd_mark(job).digest, sizeof job->row.note) != 0) {
        return DOORTALK_NOT_ACCEPTED;
    }
    job->member = dooradd_person_marked(job);
    return dooradd_may_come(job);
}

static uint16_t finish_checked(dooradd_job *job) {
    if (!parts_read(job->memory, job->request->body) || !row_taken(job) || !device_checked(job) || !way_holds(job)) {
        return DOORTALK_NOT_ACCEPTED;
    }
    return person_checked(job);
}

void dooradd_finish(const dooradd_setup *setup, const doortalk_request *request, dooradd_memory *memory) {
    dooradd_job job = {.setup = setup, .request = request, .memory = memory};
    uint16_t status;
    if (!dooradd_job_open(&job)) {
        return;
    }
    status = finish_checked(&job);
    if (status != DOORTALK_GOOD) {
        doortalk_answer(&memory->result, status);
    } else if (dooradd_events_ready(&job)) {
        dooradd_events_write(&job);
    }
    dooradd_job_close(&job);
}
