#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/keyring/src/keyring_glue.h"
#include "lib/mod/keyring/src/keyring_inner.h"

typedef struct newcomer {
    const void *public_part;
    uint16_t public_bytes;
    uint16_t machine;
    uint8_t kind;
} newcomer;

static uint32_t openers_held(const keyring_openers *openers) {
    return openers->count < KEYRING_OPENERS_MOST ? openers->count : KEYRING_OPENERS_MOST;
}

uint32_t keyring_bit(uint32_t opener) {
    return opener == 0u || opener > KEYRING_OPENERS_MOST ? 0u : UINT32_C(1) << (opener - 1u);
}

const keyring_opener *keyring_opener_of(const keyring_openers *openers, uint32_t opener) {
    for (uint32_t index = 0; index < openers_held(openers); index++) {
        if (openers->rows[index].opener == opener) return &openers->rows[index];
    }
    return NULL;
}

keyring_present keyring_present_in(const keyring_openers *openers) {
    keyring_present present = {.openers = 0};
    for (uint32_t index = 0; index < openers_held(openers); index++) {
        present.openers |= keyring_bit(openers->rows[index].opener);
        if (openers->rows[index].kind == KEYRING_PAPER) present.papers++;
        else present.machines++;
    }
    return present;
}

uint16_t keyring_free_number(const keyring_lists *lists) {
    uint32_t used = keyring_present_in(lists->openers).openers | lists->run->leaving;
    for (uint16_t opener = 1; opener <= KEYRING_OPENERS_MOST; opener++) {
        if ((used & keyring_bit(opener)) == 0u) return opener;
    }
    return 0;
}

keyring_door keyring_door_of(const keyring_openers *openers, const keyring_book *book, const keyring_run *run) {
    keyring_lists lists = {.openers = openers, .book = book, .run = run};
    if (openers->count >= KEYRING_OPENERS_MOST) return KEYRING_DOOR_FULL;
    return keyring_free_number(&lists) == 0u ? KEYRING_DOOR_NO_NUMBER : KEYRING_DOOR_OPEN;
}

const char *keyring_door_text(keyring_door door) {
    switch (door) {
    case KEYRING_DOOR_OPEN: return "An opener can come in.";
    case KEYRING_DOOR_FULL: return "There are 32 openers already. One must be taken out first.";
    case KEYRING_DOOR_NO_NUMBER:
        return "No number is free. The openers that were taken out keep theirs until the book is locked without them. Try again after that.";
    }
    return "";
}

static bool same_opener(const keyring_opener *row, const newcomer *who) {
    if (who->kind == KEYRING_MACHINE && row->kind == KEYRING_MACHINE && row->machine == who->machine) return true;
    return row->public_bytes == who->public_bytes && memcmp(row->public_part, who->public_part, who->public_bytes) == 0;
}

static bool room_for(const keyring_openers *openers, const newcomer *who) {
    if (openers->count >= KEYRING_OPENERS_MOST) return false;
    for (uint32_t index = 0; index < openers_held(openers); index++) {
        if (same_opener(&openers->rows[index], who)) return false;
    }
    return true;
}

bool keyring_may_add(const keyring_openers *openers, const keyring_asked *asked) {
    const keyring_opener *before = keyring_opener_of(openers, asked->replaces);
    bool by_itself = asked->asker_class == KEYRING_ASKER_MACHINE;
    if (!room_for(openers, &(newcomer){asked->public_part, asked->public_bytes, asked->machine, asked->kind})) return false;
    if (asked->kind == KEYRING_MACHINE) return !by_itself || openers->count == 0u;
    if (asked->replaces == 0u) return keyring_present_in(openers).papers == 0u;
    return !by_itself && before != NULL && before->kind == KEYRING_PAPER;
}

bool keyring_may_leave(const keyring_openers *openers, uint32_t opener, uint8_t why) {
    const keyring_opener *row = keyring_opener_of(openers, opener);
    keyring_present present = keyring_present_in(openers);
    if (row == NULL) return false;
    if (row->kind == KEYRING_PAPER) return why == KEYRING_REPLACED && present.papers > 1u;
    return why != KEYRING_REPLACED && present.machines > 1u;
}

static void write_opener(keyring_opener *row, const ev_head *head, const keyring_opener_added *event, const unsigned char *tail) {
    memset(row, 0, sizeof *row);
    row->added_us = head->time_us;
    row->added_seq = head->seq;
    row->person = event->person;
    row->seal_key = event->seal_key;
    row->opener = event->opener;
    row->machine = event->machine;
    row->public_bytes = event->public_bytes;
    row->name_bytes = core_at_most_u8(event->name_bytes, KEYRING_NAME_HELD_MOST);
    row->name_held = event->name_held;
    row->seal_version = event->seal_version;
    row->kind = event->kind;
    memcpy(row->public_part, tail, event->public_bytes);
    memcpy(row->name, tail + event->public_bytes, event->name_bytes);
}

void keyring_openers_on_added(keyring_openers *state, const ev_head *head, const keyring_opener_added *event, ev_bytes tail) {
    bool fits = event->public_bytes <= KEYRING_PUBLIC_MOST && event->name_bytes <= KEYRING_NAME_HELD_MOST &&
                tail.len == (uint32_t)event->public_bytes + event->name_bytes;
    if (head->cause == 0u || !fits || keyring_opener_of(state, event->opener) != NULL) return;
    if (!room_for(state, &(newcomer){tail.bytes, event->public_bytes, event->machine, event->kind})) return;
    write_opener(&state->rows[state->count], head, event, tail.bytes);
    state->count++;
}

void keyring_openers_on_removed(keyring_openers *state, const ev_head *head, const keyring_opener_removed *event) {
    uint32_t last = openers_held(state) - 1u;
    if (head->cause == 0u || !keyring_may_leave(state, event->opener, event->why)) return;
    for (uint32_t place = 0; place <= last; place++) {
        if (state->rows[place].opener != event->opener) continue;
        memmove(&state->rows[place], &state->rows[place + 1u], (size_t)(last - place) * sizeof state->rows[0]);
        memset(&state->rows[last], 0, sizeof state->rows[0]);
        state->count = last;
        return;
    }
}
