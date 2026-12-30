#include "lib/base/core/narrow.h"
#include "lib/edge/doorsign/src/doorsign_internal.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

enum { SECOND_US = 1000000 };

static core_str_t bytes_of(const uint8_t *bytes, size_t size) { return (core_str_t){(const char *)bytes, size}; }

static void put_allow(json_writer_t *json, const doorsign_job *job) {
    const passkeys_keys *keys = job->setup->rights.keys;
    uint32_t count = job->act == NULL ? 0u : passkeys_keys_held(keys);
    uint32_t given = 0;
    json_w_begin_array(json);
    for (uint32_t index = 0; index < count && given < PASSKEYS_KEYS_PER_PERSON; index++) {
        const passkeys_key *key = &keys->rows[index];
        if (key->person == job->request->person && key->id_bytes <= PASSKEYS_ID_MOST) {
            doortalk_put_bytes(json, &job->memory->work, bytes_of(key->key_id, key->id_bytes));
            given++;
        }
    }
    json_w_end_array(json);
}

static core_str_t short_words(core_str_t words) {
    return words.len <= DOORSIGN_WORDS_MOST ? words : core_str_from_cstr("?");
}

static void put_act(json_writer_t *json, const acts_open *act, const doorsign_words *words) {
    doortalk_put_key(json, "text");
    json_w_string(json, doorsign_act_of(act).text);
    doortalk_put_key(json, "beside");
    json_w_begin_array(json);
    for (size_t index = 0; index < words->beside_count && index < DOORSIGN_BESIDE_MOST; index++) {
        json_w_string(json, short_words(words->beside[index]));
    }
    json_w_end_array(json);
    doortalk_put_key(json, "asker");
    json_w_string(json, short_words(words->asker));
    doortalk_put_key(json, "until");
    json_w_i64(json, act->until_us / SECOND_US);
}

void doorsign_write_question(doorsign_job *job, const doorsign_words *words) {
    doortalk_result *result = &job->memory->result;
    core_buf_t out;
    json_writer_t json;
    if (!doortalk_answer_open(result, &out, &json)) {
        return;
    }
    doortalk_put_question(&json, &job->memory->work, &job->row, job->setup->address);
    doortalk_put_key(&json, "timeout");
    json_w_i64(&json, DOORTALK_TIMEOUT_MS);
    doortalk_put_key(&json, "allow");
    put_allow(&json, job);
    if (job->act != NULL) {
        put_act(&json, job->act, words);
    }
    json_w_end_object(&json);
    doortalk_answer_close(result, &json, &out);
}

void doorsign_write_agreed(doorsign_job *job) {
    const doorsign_parts *parts = &job->memory->parts;
    doortalk_result *result = &job->memory->result;
    acts_agreed event = {.act = job->act->act,
                         .reference = job->act->reference,
                         .person = job->key->person,
                         .key = job->key->key,
                         .random_bytes = ACTS_RANDOM_BYTES,
                         .asking_part = job->act->asking_part,
                         .device_bytes = core_at_most_u16(parts->device_bytes, ACTS_DEVICE_MOST),
                         .client_bytes = core_at_most_u16(parts->client_bytes, ACTS_CLIENT_MOST),
                         .signature_bytes = core_at_most_u16(parts->signature_bytes, ACTS_SIGNATURE_MOST)};
    result->act = job->act->act;
    doortalk_say(result, &acts_agreed_entry, &event);
    doortalk_say_more(result, bytes_of(job->row.note, sizeof job->row.note));
    doortalk_say_more(result, bytes_of(parts->device, parts->device_bytes));
    doortalk_say_more(result, bytes_of(parts->client, parts->client_bytes));
    doortalk_say_more(result, bytes_of(parts->signature, parts->signature_bytes));
}

void doorsign_not_counted(uint8_t why, doortalk_result *result) {
    doortalk_start(result);
    switch (why) {
    case ACTS_WHY_NO_RIGHT:
        doortalk_answer_text(result, DOORTALK_MAY_NOT, core_str_from_cstr("Your touch does not count here."));
        return;
    case ACTS_WHY_OVER:
    case ACTS_WHY_AGREED_ALREADY:
    case ACTS_WHY_NO_SUCH_ACT:
        doortalk_answer(result, DOORTALK_GONE);
        return;
    case ACTS_WHY_OTHER_QUESTION:
        doortalk_answer(result, DOORTALK_CHANGED);
        return;
    default:
        doortalk_answer(result, DOORTALK_NOT_NOW);
        return;
    }
}
