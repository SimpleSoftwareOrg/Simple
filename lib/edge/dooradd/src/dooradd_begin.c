#include <string.h>

#include "lib/edge/dooradd/src/dooradd_internal.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

enum { FIELD_WAY = 0, FIELD_ADDRESS, FIELD_CODE, FIELD_ACT, FIELDS };
enum { CODE_WAY_FIELDS = 2 };

static bool states_there(const dooradd_setup *setup) {
    return setup->owners != NULL && setup->members != NULL && setup->invites != NULL && setup->keys != NULL &&
           setup->sessions != NULL && setup->acts != NULL && setup->numbers != NULL;
}

static bool seals_there(const dooradd_seals *seals) {
    return seals->seal != NULL && seals->open != NULL && seals->marks != NULL;
}

bool dooradd_job_open(dooradd_job *job) {
    const dooradd_setup *setup = job->setup;
    memset(&job->memory->now, 0, sizeof job->memory->now);
    doortalk_start(&job->memory->result);
    return setup->address.len > 0 && setup->origin.len > 0 && setup->origin.len <= DOORADD_ORIGIN_MOST &&
           states_there(setup) && seals_there(&setup->seals) &&
           job->request->random != NULL && job->request->now_us >= 0;
}

void dooradd_job_close(dooradd_job *job) {
    memset(&job->memory->work, 0, sizeof job->memory->work);
    memset(&job->memory->parts, 0, sizeof job->memory->parts);
    memset(&job->memory->now, 0, sizeof job->memory->now);
}

static uint16_t who_comes(dooradd_job *job, uint8_t purpose) {
    dooradd_given *given = &job->memory->given;
    job->row.purpose = purpose;
    job->member = dooradd_person_marked(job);
    if (job->member != NULL) {
        job->row.number = job->member->person;
    } else if (purpose != PASSKEYS_BY_RESCUE) {
        job->row.fresh = 1u;
        job->row.number = dooradd_next(job->setup->members->last, given->person);
        given->person = job->row.number == 0u ? given->person : job->row.number;
    }
    return dooradd_may_come(job);
}

static void begin_code(dooradd_job *job, core_str_t address, core_str_t signs) {
    dooradd_code *code = &job->memory->code;
    uint8_t purpose = code->rescue ? PASSKEYS_BY_RESCUE : PASSKEYS_BY_CODE;
    uint16_t status = dooradd_code_good(job, address, signs);
    if (status == DOORTALK_GOOD) {
        status = who_comes(job, purpose);
    }
    if (status != DOORTALK_GOOD) {
        doortalk_answer(&job->memory->result, status);
        return;
    }
    job->row.act = code->number;
    if (dooradd_kept(&code->address, core_str_trim(address), PEOPLE_ADDRESS_MOST)) {
        dooradd_ask(job, dooradd_str(&code->address));
    }
}

static const people_invite *invite_found(dooradd_job *job, core_str_t text) {
    uint8_t *code = job->memory->parts.key_id;
    uint8_t *digest = job->memory->now.digest;
    size_t size = 0;
    if (!doortalk_bytes(text, code, DOORTALK_RANDOM_BYTES, &size) || size != DOORTALK_RANDOM_BYTES) {
        return NULL;
    }
    return sha256_of(code, DOORTALK_RANDOM_BYTES, digest) ? dooradd_invite_with(job, digest) : NULL;
}

static uint16_t invite_comes(dooradd_job *job, core_str_t text) {
    job->invite = invite_found(job, text);
    if (job->invite == NULL) {
        return DOORTALK_NOT_ACCEPTED;
    }
    if (!dooradd_invite_opened(job) || !dooradd_marked(job, dooradd_str(&job->memory->parts.address))) {
        return DOORTALK_NOT_NOW;
    }
    return who_comes(job, PASSKEYS_BY_INVITE);
}

static void begin_invite(dooradd_job *job, core_str_t text) {
    uint16_t status = invite_comes(job, text);
    if (status != DOORTALK_GOOD) {
        doortalk_answer(&job->memory->result, status);
        return;
    }
    job->row.act = job->invite->invite;
    dooradd_ask(job, dooradd_name_shown(&job->memory->parts));
}

static bool only(const doortalk_field *rows, const char *way, size_t extra) {
    size_t found = 0;
    for (size_t index = 0; index < FIELDS; index++) {
        found += rows[index].found ? 1u : 0u;
    }
    return found == extra + 1u && core_str_eq(rows[FIELD_WAY].value, core_str_from_cstr(way));
}

static void begin_way(dooradd_job *job, const doortalk_field *rows) {
    if (only(rows, "code", CODE_WAY_FIELDS) && rows[FIELD_ADDRESS].found && rows[FIELD_CODE].found) {
        begin_code(job, rows[FIELD_ADDRESS].value, rows[FIELD_CODE].value);
    } else if (only(rows, "invite", 1) && rows[FIELD_CODE].found) {
        begin_invite(job, rows[FIELD_CODE].value);
    } else if (only(rows, "second", 0) || (only(rows, "second", 1) && rows[FIELD_ACT].found)) {
        dooradd_second(job, &rows[FIELD_ACT]);
    } else {
        doortalk_answer(&job->memory->result, DOORTALK_NOT_ACCEPTED);
    }
}

void dooradd_begin(const dooradd_setup *setup, const doortalk_request *request, dooradd_memory *memory) {
    dooradd_job job = {.setup = setup, .request = request, .memory = memory};
    doortalk_field rows[FIELDS] = {{.name = core_str_from_cstr("way")},
                                   {.name = core_str_from_cstr("address")},
                                   {.name = core_str_from_cstr("code")},
                                   {.name = core_str_from_cstr("act"), .number = true}};
    doortalk_fields fields = {rows, FIELDS};
    if (!dooradd_job_open(&job) || request->browser == NULL) {
        return;
    }
    if (doortalk_read(request->body, &fields, &memory->work)) {
        begin_way(&job, rows);
    } else {
        doortalk_answer(&memory->result, DOORTALK_NOT_ACCEPTED);
    }
    dooradd_job_close(&job);
}
