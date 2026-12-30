#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/edge/dooradd/src/dooradd_internal.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/acts/catalog/acts_rules.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"

enum { TEXT_ROOM = 160, BYTE_BITS = 8 };

static const char subject_words[] = "passkey 1";
static const int64_t act_us = (int64_t)DOORADD_ACT_MINUTES * CORE_SECONDS_PER_MINUTE * CORE_MICROS_PER_SECOND;
static const int64_t yes_us = (int64_t)ACTS_USE_MINUTES * CORE_SECONDS_PER_MINUTE * CORE_MICROS_PER_SECOND;

typedef struct subject {
    uint8_t words[sizeof subject_words - 1u];
    uint8_t person[DOORTALK_PERSON_BYTES];
} subject;

_Static_assert(sizeof(subject) == 13, "the words of the subject have no gap");

void dooradd_act_told(uint64_t act, doortalk_result *result) {
    char digits[DOORTALK_NUMBER_SIGNS + 2];
    core_buf_t number;
    core_buf_t out;
    json_writer_t json;
    if (!core_buf_init(&number, digits, sizeof digits) || !doortalk_answer_open(result, &out, &json)) {
        return;
    }
    core_buf_put_u64(&number, act);
    doortalk_put_key(&json, "act");
    json_w_string(&json, core_buf_str(&number));
    json_w_end_object(&json);
    doortalk_answer_close(result, &json, &out);
}

static bool subject_made(dooradd_job *job) {
    subject about;
    memcpy(about.words, subject_words, sizeof about.words);
    doortalk_person(job->request->person, about.person);
    return sha256_of(&about, sizeof about, job->memory->now.digest);
}

static bool is_question(const dooradd_job *job, const acts_open *row) {
    uint32_t person = job->request->person;
    return row->kind == ACTS_NEW_PASSKEY && row->asking_part == ACTS_PART_PEOPLE && row->whose == person &&
           row->asker == person && row->asker_class == ACTS_ASKER_PERSON &&
           memcmp(row->subject_digest, job->memory->now.digest, sizeof row->subject_digest) == 0;
}

static const acts_open *asked_already(const dooradd_job *job) {
    const acts_waiting *acts = job->setup->acts;
    for (uint32_t index = 0; index < acts_held(acts); index++) {
        const acts_open *row = &acts->rows[index];
        if (is_question(job, row) && row->person == 0u && !acts_over(row, job->request->now_us)) {
            return row;
        }
    }
    return NULL;
}

static bool yes_good(const acts_open *row, int64_t now_us) {
    return !acts_over(row, now_us) && row->until_us - now_us <= yes_us;
}

const acts_open *dooradd_second_still(dooradd_job *job, uint64_t number) {
    const acts_open *row = acts_of(job->setup->acts, number);
    if (row == NULL || !subject_made(job) || !is_question(job, row) || row->person != job->request->person) {
        return NULL;
    }
    if (!yes_good(row, job->request->now_us) || dooradd_used(&job->memory->given, DOORADD_USED_ACT, number)) {
        return NULL;
    }
    return row;
}

static bool question_made(const dooradd_job *job, acts_asked *event, core_buf_t *text) {
    int64_t now_us = job->request->now_us;
    uint16_t text_bytes = 0;
    core_buf_put_str(text, core_str_from_cstr("Add one more passkey for person "));
    core_buf_put_u64(text, job->request->person);
    core_buf_put_str(text, core_str_from_cstr(". Whoever has this passkey can sign in as this person."));
    if (core_buf_overflow(text) || !core_narrow_u16(core_buf_len(text), &text_bytes)) return false;
    *event = (acts_asked){.until_us = now_us > INT64_MAX - act_us ? INT64_MAX : now_us + act_us,
                          .asker = job->request->person, .whose = job->request->person,
                          .kind = ACTS_NEW_PASSKEY, .text_bytes = text_bytes,
                          .asker_class = ACTS_ASKER_PERSON, .asking_part = ACTS_PART_PEOPLE};
    for (size_t index = 0; index < sizeof event->reference; index++) {
        event->reference = event->reference << BYTE_BITS | job->request->random[index];
    }
    memcpy(event->subject_digest, job->memory->now.digest, sizeof event->subject_digest);
    return true;
}

static void second_asked(dooradd_job *job) {
    doortalk_result *result = &job->memory->result;
    acts_asked event;
    char room[TEXT_ROOM];
    core_buf_t text;
    if (!core_buf_init(&text, room, sizeof room) || !question_made(job, &event, &text)) {
        return;
    }
    if (acts_may_ask(job->setup->acts, &event, job->request->now_us) != ACTS_IS_NEW) {
        doortalk_answer(result, DOORTALK_TOO_MANY);
        return;
    }
    doortalk_answer(result, DOORTALK_GOOD);
    doortalk_say(result, &acts_asked_entry, &event);
    doortalk_say_more(result, core_buf_str(&text));
}

static bool member_opened(dooradd_job *job) {
    const people_person *row = job->member;
    dooradd_parts *parts = &job->memory->parts;
    personseal_label label = {.key_number = row->person, .key_sort = PERSONSEAL_OF_PERSON,
                              .key_version = row->seal_version, .text_sort = PERSONSEAL_ADDRESS};
    if (row->held != PEOPLE_SEALED || row->address_bytes > sizeof row->address || row->name_bytes > sizeof row->name) {
        return false;
    }
    if (!dooradd_opened(job, &label, (core_str_t){row->address, row->address_bytes}, &parts->address)) {
        return false;
    }
    label.text_sort = PERSONSEAL_NAME;
    return dooradd_opened(job, &label, (core_str_t){row->name, row->name_bytes}, &parts->person_name);
}

static void second_touched(dooradd_job *job, const doortalk_field *act) {
    doortalk_result *result = &job->memory->result;
    uint64_t number = 0;
    if (!doortalk_number(act->value, &number)) {
        doortalk_answer(result, DOORTALK_NOT_ACCEPTED);
        return;
    }
    job->act = dooradd_second_still(job, number);
    if (job->act == NULL) {
        doortalk_answer(result, DOORTALK_GONE);
        return;
    }
    if (!member_opened(job)) {
        return;
    }
    job->row.act = number;
    job->row.number = job->request->person;
    job->row.purpose = PASSKEYS_BY_TOUCH;
    dooradd_ask(job, dooradd_name_shown(&job->memory->parts));
}

static void second_question(dooradd_job *job) {
    const acts_open *open;
    if (!subject_made(job)) {
        return;
    }
    open = asked_already(job);
    if (open != NULL) {
        dooradd_act_told(open->act, &job->memory->result);
    } else {
        second_asked(job);
    }
}

void dooradd_second(dooradd_job *job, const doortalk_field *act) {
    doortalk_result *result = &job->memory->result;
    uint32_t person = job->request->person;
    if (person == 0u) {
        doortalk_answer(result, DOORTALK_NOT_SIGNED_IN);
        return;
    }
    job->member = people_person_of(job->setup->members, person);
    if (job->member == NULL || passkeys_count_of(job->setup->keys, person) == 0u) {
        doortalk_answer_text(result, DOORTALK_MAY_NOT, core_str_from_cstr("You have no passkey here."));
    } else if (passkeys_count_of(job->setup->keys, person) >= PASSKEYS_KEYS_PER_PERSON) {
        doortalk_answer_text(result, DOORTALK_MAY_NOT, core_str_from_cstr("You have eight passkeys. Remove one first."));
    } else if (act->found) {
        second_touched(job, act);
    } else {
        second_question(job);
    }
}
