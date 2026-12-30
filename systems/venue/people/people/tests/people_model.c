#include "lib/sim/testfit/testfit.h"
#include "systems/venue/people/people/tests/people_model.h"

#include <string.h>

static unsigned char lower(unsigned char letter) {
    return letter >= 'A' && letter <= 'Z' ? testfit_signed_u8(letter + ('a' - 'A')) : letter;
}

static uint32_t lead_need(uint32_t lead) {
    if (lead >= 0xF0u && lead <= 0xF7u) return 3u;
    if (lead >= 0xE0u && lead <= 0xEFu) return 2u;
    return lead >= 0xC0u && lead <= 0xDFu ? 1u : 0u;
}

static bool code_ok(uint32_t code, uint32_t need) {
    uint32_t minimum = need == 3u ? 0x10000u : (need == 2u ? 0x800u : 0x80u);
    return code >= minimum && code <= 0x10FFFFu && !(code >= 0xD800u && code <= 0xDFFFu);
}

static uint32_t sequence_length(const model_span *name, uint32_t place) {
    uint32_t lead = name->text[place];
    uint32_t need = lead_need(lead);
    uint32_t code = lead & (0x7Fu >> (need + 1u));
    if (need == 0u || place + need >= name->bytes) return 0;
    for (uint32_t step = 1; step <= need; step++) {
        unsigned char next = name->text[place + step];
        if (next < 0x80u || next > 0xBFu) return 0;
        code = (code << 6) | (next & 0x3Fu);
    }
    return code_ok(code, need) ? need + 1u : 0u;
}

bool model_name_ok(const model_span *name) {
    uint32_t place = 0;
    if (name->bytes == 0 || name->bytes > PEOPLE_NAME_MAX) return false;
    if (name->text[0] == ' ' || name->text[name->bytes - 1u] == ' ') return false;
    while (place < name->bytes) {
        unsigned char lead = name->text[place];
        uint32_t length = 1;
        if (lead < 0x20u || lead == 0x7Fu) return false;
        if (lead >= 0x80u) length = sequence_length(name, place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

bool model_email_ok(const model_span *email) {
    uint32_t signs = 0;
    if (email->bytes < 3u || email->bytes > PEOPLE_EMAIL_MAX) return false;
    for (uint32_t place = 0; place < email->bytes; place++) {
        if (email->text[place] <= 0x20u || email->text[place] > 0x7Eu) return false;
        if (email->text[place] == '@') signs++;
    }
    return signs == 1u && email->text[0] != '@' && email->text[email->bytes - 1u] != '@';
}

bool model_exists(const venue_people_people *people, uint32_t person) {
    uint32_t last = people->n_people < PEOPLE_CAP ? people->n_people : PEOPLE_CAP;
    return person >= 1u && person <= last;
}

bool model_active(const venue_people_people *people, uint32_t person) {
    return model_exists(people, person) && people->person[person - 1u].active != 0;
}

static model_span span_of(const char *field, uint32_t capacity) {
    model_span span = {0};
    while (span.bytes < capacity && field[span.bytes] != 0) span.bytes++;
    memcpy(span.text, field, span.bytes);
    return span;
}

model_span model_email_of(const venue_people_people *people, uint32_t person) {
    model_span none = {0};
    return model_exists(people, person) ? span_of(people->person[person - 1u].email, PEOPLE_EMAIL_MAX) : none;
}

model_span model_name_of(const venue_people_people *people, uint32_t person) {
    model_span none = {0};
    return model_exists(people, person) ? span_of(people->person[person - 1u].name, PEOPLE_NAME_MAX) : none;
}

bool model_same(const model_span *left, const model_span *right) {
    return left->bytes == right->bytes && memcmp(left->text, right->text, left->bytes) == 0;
}

static bool same_email(const model_span *left, const model_span *right) {
    if (left->bytes != right->bytes) return false;
    for (uint32_t place = 0; place < left->bytes; place++) {
        if (lower(left->text[place]) != lower(right->text[place])) return false;
    }
    return true;
}

uint32_t model_holder(const venue_people_people *people, const model_span *email, uint32_t except) {
    if (email->bytes == 0 || email->bytes > PEOPLE_EMAIL_MAX) return 0;
    for (uint32_t person = 1; model_exists(people, person); person++) {
        model_span held = model_email_of(people, person);
        if (person != except && model_active(people, person) && same_email(&held, email)) return person;
    }
    return 0;
}

bool model_was_removed(const venue_people_people *people, const model_span *email) {
    bool removed = false;
    if (email->bytes == 0 || model_holder(people, email, 0) != 0u) return false;
    for (uint32_t person = 1; model_exists(people, person); person++) {
        model_span held = model_email_of(people, person);
        if (same_email(&held, email)) removed = true;
    }
    return removed;
}

static bool model_owners_fit(const people_owners_seeded *seeded, const uint32_t *lengths, uint32_t tail_bytes) {
    uint32_t sum = 0;
    bool fits = seeded->count <= 4u && seeded->reserved[0] == 0 && seeded->reserved[1] == 0 && seeded->reserved[2] == 0;
    for (uint32_t index = 0; index < 4u; index++) {
        bool short_or_long = lengths[index] < 3u || lengths[index] > 64u;
        if (index < seeded->count ? short_or_long : lengths[index] != 0u) fits = false;
        sum += lengths[index];
    }
    return fits && sum == tail_bytes;
}

void model_fold_owners(model_owners *owners, const people_owners_seeded *seeded, const unsigned char *tail,
                       uint32_t tail_bytes) {
    uint32_t lengths[4] = {seeded->email_1_bytes, seeded->email_2_bytes, seeded->email_3_bytes, seeded->email_4_bytes};
    uint32_t used = 0;
    if (!model_owners_fit(seeded, lengths, tail_bytes)) return;
    memset(owners, 0, sizeof *owners);
    owners->count = seeded->count;
    for (uint32_t index = 0; index < owners->count; index++) {
        owners->email[index].bytes = lengths[index];
        memcpy(owners->email[index].text, tail + used, lengths[index]);
        used += lengths[index];
    }
}

bool model_owners_match(const model_owners *owners, const people_owners *state) {
    if (state->count != owners->count) return false;
    for (uint32_t index = 0; index < 4u; index++) {
        uint32_t bytes = index < owners->count ? owners->email[index].bytes : 0u;
        char padded[64] = {0};
        if (state->email_bytes[index] != bytes) return false;
        memcpy(padded, owners->email[index].text, bytes);
        if (memcmp(padded, state->email[index], sizeof padded) != 0) return false;
    }
    return true;
}

bool model_owner_listed(const model_owners *owners, const model_span *email) {
    if (owners == NULL || email->bytes == 0u) return false;
    for (uint32_t index = 0; index < owners->count; index++) {
        if (same_email(email, &owners->email[index])) return true;
    }
    return false;
}

bool model_owner_refuses(const model_case *input) {
    model_span held;
    if (input->owners == NULL || input->owners->count == 0u) return false;
    if (input->call.ticket.caller != 1u || !model_active(input->people, input->call.ticket.person)) return true;
    held = model_email_of(input->people, input->call.ticket.person);
    return !model_owner_listed(input->owners, &held);
}

void model_clear(model_output *output) {
    memset(output, 0, sizeof *output);
}

unsigned char *people_model_push(model_output *output, uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    model_record *record;
    if (output->count >= MODEL_RECORDS) return NULL;
    record = &output->record[output->count];
    output->count++;
    record->kind = kind;
    record->length = fixed_bytes;
    memcpy(record->bytes, fixed, fixed_bytes);
    return record->bytes;
}

void model_append(model_output *output, const model_span *text) {
    model_record *record = &output->record[output->count - 1u];
    if (record->length + text->bytes > MODEL_RECORD_BYTES) return;
    memcpy(record->bytes + record->length, text->text, text->bytes);
    record->length += text->bytes;
}
