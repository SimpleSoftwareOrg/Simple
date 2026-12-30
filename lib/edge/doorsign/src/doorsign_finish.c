#include <string.h>

#include "lib/edge/doorsign/src/doorsign_internal.h"
#include "lib/fmt/passkeydata/passkeydata.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

static void refuse(doorsign_job *job, uint8_t reason) {
    passkeys_refused event = {.key = job->key == NULL ? 0u : job->key->key,
                              .times = 1u,
                              .reason = reason,
                              .purpose = job->row.purpose == 0u ? PASSKEYS_FOR_SIGN_IN : job->row.purpose};
    doortalk_refused(&job->memory->result, &event);
}

static const passkeys_key *key_with(const passkeys_keys *keys, const doorsign_parts *parts) {
    uint32_t count = passkeys_keys_held(keys);
    for (uint32_t index = 0; index < count; index++) {
        const passkeys_key *key = &keys->rows[index];
        if (key->id_bytes == parts->key_id_bytes && memcmp(key->key_id, parts->key_id, parts->key_id_bytes) == 0) {
            return key;
        }
    }
    return NULL;
}

static bool challenge_read(doorsign_memory *memory, uint8_t challenge[PASSKEYCHECK_CHALLENGE_BYTES]) {
    char *scratch = memory->work.check.scratch;
    core_str_t text = {(const char *)memory->parts.client, memory->parts.client_bytes};
    passkeydata_client client;
    size_t size = 0;
    if (passkeydata_client_read(text, scratch, sizeof memory->work.check.scratch, &client) != PASSKEYDATA_OK) {
        return false;
    }
    return doortalk_bytes(client.challenge, challenge, PASSKEYCHECK_CHALLENGE_BYTES, &size) &&
           size == PASSKEYCHECK_CHALLENGE_BYTES;
}

static uint8_t row_taken(doorsign_job *job) {
    uint8_t challenge[PASSKEYCHECK_CHALLENGE_BYTES] = {0};
    doortalk_ticket ticket = {job->request->browser, challenge, job->request->now_us};
    if (!challenge_read(job->memory, challenge)) {
        return PASSKEYS_BAD_DATA;
    }
    if (job->request->browser == NULL || !doortalk_open_take(&job->memory->table, &ticket, &job->row)) {
        return PASSKEYS_BAD_CHALLENGE;
    }
    return 0;
}

static bool is_member(const people_members *members, uint32_t person) {
    uint32_t count = members->count < PEOPLE_MOST ? members->count : PEOPLE_MOST;
    for (uint32_t index = 0; index < count; index++) {
        if (members->rows[index].person == person) {
            return true;
        }
    }
    return false;
}

static bool user_fits(const doorsign_parts *parts, uint32_t person) {
    uint8_t wanted[DOORTALK_PERSON_BYTES];
    doortalk_person(person, wanted);
    return parts->user_bytes == 0 ||
           (parts->user_bytes == sizeof wanted && memcmp(parts->user, wanted, sizeof wanted) == 0);
}

static uint8_t person_checked(const doorsign_job *job) {
    const passkeys_key *key = job->key;
    bool for_act = job->row.purpose == PASSKEYS_FOR_ACT;
    if (key == NULL) {
        return PASSKEYS_BAD_KEY;
    }
    if (for_act && (job->request->person != job->row.number || key->person != job->row.number)) {
        return PASSKEYS_BAD_PERSON;
    }
    if (!is_member(job->setup->rights.members, key->person) || !user_fits(&job->memory->parts, key->person)) {
        return PASSKEYS_BAD_PERSON;
    }
    return 0;
}

static bool act_open(doorsign_job *job) {
    doorsign_act act;
    if (job->row.purpose != PASSKEYS_FOR_ACT) {
        return true;
    }
    job->act = acts_of(job->setup->acts, job->row.act);
    if (job->act == NULL || job->act->person != 0u || acts_over(job->act, job->request->now_us)) {
        return false;
    }
    act = doorsign_act_of(job->act);
    return doorsign_challenge(&act, job->row.note, job->row.challenge);
}

static passkeycheck_code touch_checked(doorsign_job *job, passkeycheck_used *used) {
    const doorsign_parts *parts = &job->memory->parts;
    passkeycheck_passkey stored = {.key_id = job->key->key_id,
                                   .counter = job->key->counter,
                                   .id_size = job->key->id_bytes,
                                   .flags = job->key->flags};
    passkeycheck_question question = {job->setup->address, job->setup->origin, job->row.challenge, &stored};
    passkeycheck_answer answer = {.client = {(const char *)parts->client, parts->client_bytes},
                                  .device = {parts->device, parts->device_bytes},
                                  .signature = {parts->signature, parts->signature_bytes}};
    if (es256_key_set(&stored.key, job->key->point_x, job->key->point_y) != ES256_OK) {
        return PASSKEYCHECK_E_POINT;
    }
    return passkeycheck_touch(&question, &answer, &job->memory->work.check, used);
}

static doortalk_session session_of(const doorsign_job *job) {
    return (doortalk_session){.numbers = job->setup->numbers,
                              .sessions = job->setup->sessions,
                              .random = job->request->random,
                              .now_us = job->request->now_us,
                              .person = job->key->person,
                              .key = job->key->key};
}

static void write_good(doorsign_job *job, const passkeycheck_used *used) {
    doortalk_result *result = &job->memory->result;
    doortalk_session session = session_of(job);
    passkeys_used event = {.act = job->row.act,
                           .key = job->key->key,
                           .person = job->key->person,
                           .counter = used->counter,
                           .purpose = job->row.purpose,
                           .flags = used->flags};
    if (job->act == NULL && !doortalk_session_may(&session)) {
        return;
    }
    doortalk_answer(result, DOORTALK_GOOD);
    doortalk_say(result, &passkeys_used_entry, &event);
    if (job->act == NULL) {
        doortalk_session_open(&session, result);
    } else {
        doorsign_write_agreed(job);
    }
}

static void finish_row(doorsign_job *job) {
    passkeycheck_used used = {0};
    passkeycheck_code code;
    uint8_t reason = person_checked(job);
    if (reason != 0u) {
        refuse(job, reason);
        return;
    }
    if (!act_open(job)) {
        doortalk_answer(&job->memory->result, DOORTALK_GONE);
        return;
    }
    code = touch_checked(job, &used);
    if (code != PASSKEYCHECK_OK) {
        refuse(job, doortalk_reason(code));
        return;
    }
    write_good(job, &used);
}

void doorsign_finish(const doorsign_setup *setup, const doortalk_request *request, doorsign_memory *memory) {
    doorsign_job job = {.setup = setup, .request = request, .memory = memory};
    uint8_t reason;
    if (!doorsign_job_open(&job)) {
        return;
    }
    if (!doorsign_parts_read(memory, request->body)) {
        refuse(&job, PASSKEYS_BAD_DATA);
        return;
    }
    job.key = key_with(setup->rights.keys, &memory->parts);
    reason = row_taken(&job);
    if (reason != 0u) {
        refuse(&job, reason);
        return;
    }
    finish_row(&job);
}
