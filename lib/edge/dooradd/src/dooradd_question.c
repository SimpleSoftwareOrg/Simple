#include <string.h>

#include "lib/edge/dooradd/src/dooradd_internal.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

static const char link_path[] = "/door/add#";

static core_str_t bytes_of(const uint8_t *bytes, size_t size) { return (core_str_t){(const char *)bytes, size}; }

static void put_user(json_writer_t *json, dooradd_job *job, core_str_t name) {
    uint8_t person[DOORTALK_PERSON_BYTES];
    doortalk_person(job->row.number, person);
    json_w_begin_object(json);
    doortalk_put_key(json, "id");
    doortalk_put_bytes(json, &job->memory->work, bytes_of(person, sizeof person));
    doortalk_put_key(json, "name");
    json_w_string(json, name);
    json_w_end_object(json);
}

static void put_exclude(json_writer_t *json, dooradd_job *job) {
    const passkeys_keys *keys = job->setup->keys;
    uint32_t count = job->row.purpose == PASSKEYS_BY_RESCUE ? 0u : passkeys_keys_held(keys);
    uint32_t given = 0;
    json_w_begin_array(json);
    for (uint32_t index = 0; index < count && given < PASSKEYS_KEYS_PER_PERSON; index++) {
        const passkeys_key *key = &keys->rows[index];
        if (key->person == job->row.number && key->id_bytes <= PASSKEYS_ID_MOST) {
            doortalk_put_bytes(json, &job->memory->work, bytes_of(key->key_id, key->id_bytes));
            given++;
        }
    }
    json_w_end_array(json);
}

static void write_question(dooradd_job *job, core_str_t name) {
    doortalk_result *result = &job->memory->result;
    core_buf_t out;
    json_writer_t json;
    if (!doortalk_answer_open(result, &out, &json)) {
        return;
    }
    doortalk_put_question(&json, &job->memory->work, &job->row, job->setup->address);
    doortalk_put_key(&json, "user");
    put_user(&json, job, name);
    doortalk_put_key(&json, "exclude");
    put_exclude(&json, job);
    json_w_end_object(&json);
    doortalk_answer_close(result, &json, &out);
}

core_str_t dooradd_name_shown(const dooradd_parts *parts) {
    return dooradd_str(parts->person_name.size > 0 ? &parts->person_name : &parts->address);
}

void dooradd_ask(dooradd_job *job, core_str_t name) {
    const doortalk_request *request = job->request;
    job->row.until_us = doortalk_open_end(request->now_us);
    memcpy(job->row.browser, request->browser, sizeof job->row.browser);
    memcpy(job->row.challenge, request->random, sizeof job->row.challenge);
    if (job->row.purpose != PASSKEYS_BY_TOUCH) {
        memcpy(job->row.note, dooradd_mark(job).digest, sizeof job->row.note);
    }
    if (!doortalk_open_add(&job->memory->table, &job->row, request->now_us)) {
        doortalk_answer(&job->memory->result, DOORTALK_TOO_MANY);
        return;
    }
    write_question(job, name);
}

void dooradd_answer_link(dooradd_job *job) {
    char signs[DOORTALK_TOKEN_SIGNS];
    doortalk_work *work = &job->memory->work;
    doortalk_result *result = &job->memory->result;
    core_buf_t link;
    core_buf_t out;
    json_writer_t json;
    if (!core_buf_init(&link, work->text, sizeof work->text) || !doortalk_answer_open(result, &out, &json)) {
        return;
    }
    core_buf_put_str(&link, job->setup->origin);
    core_buf_put_str(&link, core_str_from_cstr(link_path));
    core_buf_put(&link, signs, doortalk_text(job->request->random, DOORTALK_RANDOM_BYTES, signs));
    doortalk_put_key(&json, "link");
    json_w_string(&json, core_buf_str(&link));
    json_w_end_object(&json);
    doortalk_answer_close(result, &json, &out);
}
