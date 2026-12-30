#include <limits.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/keyring/src/keyring_glue.h"
#include "lib/mod/keyring/src/keyring_inner.h"

enum { MACHINE_PLACE = 2, REPLACES_PLACE = 4, BYTES_PLACE = 6, SINCE_PLACE = 8, OUT_BYTES = 16 };
enum { SHORT_GROUPS = 5, GROUP_BYTES = 2, GROUP_SIGNS = 5, HALF_BYTE = 4, LOW_HALF = 15 };

static void put_number(unsigned char *place, uint64_t value, uint32_t bytes) {
    for (uint32_t index = 0; index < bytes; index++) place[index] = value >> (index * CHAR_BIT) & UINT8_MAX;
}

static uint64_t bits_of(int64_t time_us) {
    uint64_t bits = 0;
    memcpy(&bits, &time_us, sizeof bits);
    return bits;
}

uint16_t keyring_act_kind(uint8_t kind) {
    return kind == KEYRING_PAPER ? ACTS_PAPER_OPENER : ACTS_MACHINE_IN;
}

bool keyring_question_digest(const keyring_openers *openers, const keyring_asked *row, keyring_scratch *room, uint8_t digest[ACTS_DIGEST_BYTES]) {
    const keyring_opener *before = keyring_opener_of(openers, row->replaces);
    unsigned char *question = room->question;
    memset(question, 0, KEYRING_QUESTION_BYTES);
    question[0] = row->kind;
    put_number(question + MACHINE_PLACE, row->machine, sizeof row->machine);
    put_number(question + REPLACES_PLACE, row->replaces, sizeof row->replaces);
    put_number(question + BYTES_PLACE, row->public_bytes, sizeof row->public_bytes);
    if (before != NULL) put_number(question + SINCE_PLACE, bits_of(before->added_us), sizeof before->added_us);
    memcpy(question + KEYRING_QUESTION_BYTES, row->public_part, row->public_bytes);
    return sha256_of(question, (size_t)KEYRING_QUESTION_BYTES + row->public_bytes, digest);
}

bool keyring_out_digest(const keyring_opener *opener, uint8_t why, uint8_t digest[ACTS_DIGEST_BYTES]) {
    unsigned char question[OUT_BYTES] = {0};
    put_number(question, opener->opener, sizeof opener->opener);
    question[MACHINE_PLACE] = why;
    put_number(question + SINCE_PLACE, bits_of(opener->added_us), sizeof opener->added_us);
    return sha256_of(question, sizeof question, digest);
}

bool keyring_short_form(const char *public_part, uint32_t public_bytes, char text[KEYRING_SHORT_FORM_BYTES]) {
    static const char signs[] = "0123456789abcdef";
    uint8_t digest[SHA256_BYTES];
    memset(text, 0, KEYRING_SHORT_FORM_BYTES);
    if (!sha256_of(public_part, public_bytes, digest)) return false;
    memset(text, ' ', KEYRING_SHORT_FORM_BYTES - 1);
    for (uint32_t index = 0; index < SHORT_GROUPS * GROUP_BYTES; index++) {
        char *place = text + index / GROUP_BYTES * GROUP_SIGNS + index % GROUP_BYTES * 2u;
        place[0] = signs[digest[index] >> HALF_BYTE];
        place[1] = signs[digest[index] & LOW_HALF];
    }
    return true;
}

bool keyring_question_good(const keyring_opener_asked *event, uint32_t tail_bytes) {
    if (event->public_bytes > KEYRING_PUBLIC_MOST || event->name_bytes > KEYRING_NAME_HELD_MOST) return false;
    if (tail_bytes != (uint32_t)event->public_bytes + event->name_bytes) return false;
    return event->kind == KEYRING_PAPER ? event->machine == 0u : event->replaces == 0u;
}

void keyring_write_asked(keyring_asked *row, uint64_t asked, const keyring_opener_asked *event, const unsigned char *tail) {
    memset(row, 0, sizeof *row);
    row->asked = asked;
    row->person = event->person;
    row->seal_key = event->seal_key;
    row->machine = event->machine;
    row->replaces = event->replaces;
    row->public_bytes = event->public_bytes;
    row->name_bytes = event->name_bytes & UINT8_MAX;
    row->name_held = event->name_held;
    row->seal_version = event->seal_version;
    row->kind = event->kind;
    row->asker_class = event->asker_class;
    memcpy(row->public_part, tail, event->public_bytes);
    memcpy(row->name, tail + event->public_bytes, event->name_bytes);
}

uint32_t keyring_waiting_held(const keyring_waiting *waiting) {
    return waiting->count < KEYRING_WAITING_MOST ? waiting->count : KEYRING_WAITING_MOST;
}

uint32_t keyring_waiting_open(const keyring_waiting *waiting) {
    uint32_t open = 0;
    for (uint32_t index = 0; index < keyring_waiting_held(waiting); index++) {
        if (waiting->rows[index].act != 0u) open++;
    }
    return open;
}

const keyring_asked *keyring_asked_of(const keyring_waiting *waiting, uint64_t reference, uint64_t act) {
    for (uint32_t index = 0; index < keyring_waiting_held(waiting); index++) {
        const keyring_asked *row = &waiting->rows[index];
        if (row->act != 0u && row->act == act && row->asked == reference) return row;
    }
    return NULL;
}

static void drop_question(keyring_waiting *state, uint32_t place) {
    uint32_t last = keyring_waiting_held(state) - 1u;
    memmove(&state->rows[place], &state->rows[place + 1u], (size_t)(last - place) * sizeof state->rows[0]);
    memset(&state->rows[last], 0, sizeof state->rows[0]);
    state->count = last;
}

static void drop_without_act(keyring_waiting *state) {
    uint32_t place = 0;
    while (place < keyring_waiting_held(state)) {
        if (state->rows[place].act == 0u) {
            drop_question(state, place);
        } else {
            place++;
        }
    }
}

void keyring_waiting_on_opener_asked(keyring_waiting *state, const ev_head *head, const keyring_opener_asked *event, ev_bytes tail) {
    drop_without_act(state);
    if (!keyring_question_good(event, tail.len) || state->count >= KEYRING_WAITING_MOST) return;
    keyring_write_asked(&state->rows[state->count], head->seq, event, tail.bytes);
    state->count++;
}

void keyring_waiting_on_act_asked(keyring_waiting *state, const ev_head *head, const acts_asked *event, ev_bytes tail) {
    (void)tail;
    if (event->asking_part != ACTS_PART_KEYS || head->cause != event->reference) return;
    for (uint32_t index = 0; index < keyring_waiting_held(state); index++) {
        keyring_asked *row = &state->rows[index];
        if (row->asked == event->reference && row->act == 0u && keyring_act_kind(row->kind) == event->kind) row->act = head->seq;
    }
}

void keyring_waiting_on_act_ended(keyring_waiting *state, const ev_head *head, const acts_ended *event) {
    (void)head;
    for (uint32_t place = 0; place < keyring_waiting_held(state); place++) {
        const keyring_asked *row = &state->rows[place];
        if (event->asking_part != ACTS_PART_KEYS || row->act != event->act || row->asked != event->reference) continue;
        drop_question(state, place);
        return;
    }
}

static void put_text(core_buf_t *text, const keyring_asked *row, const char *short_form) {
    if (row->kind == KEYRING_MACHINE) {
        core_buf_put_str(text, core_str_from_cstr("Machine "));
        core_buf_put_u64(text, row->machine);
        core_buf_put_str(text, core_str_from_cstr(" is let in and can open every key."));
    } else if (row->replaces == 0u) {
        core_buf_put_str(text, core_str_from_cstr("The first paper opener comes in and can open every key."));
    } else {
        core_buf_put_str(text, core_str_from_cstr("Another paper opener takes the place of opener "));
        core_buf_put_u64(text, row->replaces);
        core_buf_put_str(text, core_str_from_cstr(" and can open every key. The old paper still opens old copies of the file."));
    }
    core_buf_put_str(text, core_str_from_cstr(" The short form of its public part is "));
    core_buf_put_str(text, core_str_from_cstr(short_form));
    core_buf_put_str(text, core_str_from_cstr(". Agree only when the same stands where it was made."));
}

bool keyring_ask_act(const keyring_openers *openers, uint64_t reference, keyring_scratch *room, ev_out *out) {
    const keyring_asked *row = &room->row;
    char short_form[KEYRING_SHORT_FORM_BYTES];
    unsigned char *tail = NULL;
    core_buf_t text;
    acts_asked asked = {.until_us = INT64_MAX, .reference = reference, .asker = row->person, .kind = keyring_act_kind(row->kind),
                        .asker_class = row->asker_class, .asking_part = ACTS_PART_KEYS};
    if (!keyring_question_digest(openers, row, room, asked.subject_digest)) return false;
    if (!keyring_short_form(row->public_part, row->public_bytes, short_form)) return false;
    if (!core_buf_init(&text, room->text, sizeof room->text)) return false;
    put_text(&text, row, short_form);
    asked.text_bytes = core_buf_str(&text).len & UINT16_MAX;
    tail = keyring_emit_act_asked(out, &asked, asked.text_bytes);
    if (tail == NULL) return false;
    memcpy(tail, room->text, asked.text_bytes);
    ev_commit(out);
    return true;
}
