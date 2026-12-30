#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/keyring/src/keyring_glue.h"
#include "lib/mod/keyring/src/keyring_inner.h"

enum { KEYS_OF_ONE_FORM = KEYRING_KEYS_MOST / 2 };

uint32_t keyring_keys_held(const keyring_keys *keys) {
    return keys->count < KEYRING_KEYS_MOST ? keys->count : KEYRING_KEYS_MOST;
}

bool keyring_without_value(const keyring_key *row) {
    return row->action == KEYRING_REMOVED || row->action == KEYRING_MISSING_AT_START;
}

static uint32_t place_of(const keyring_keys *keys, uint16_t key) {
    uint32_t place = 0;
    while (place < keyring_keys_held(keys) && keys->rows[place].key != key) place++;
    return place;
}

static keyring_key *row_of(keyring_keys *state, uint16_t key) {
    uint32_t place = place_of(state, key);
    return place < keyring_keys_held(state) ? &state->rows[place] : NULL;
}

static keyring_key *longest_removed(keyring_keys *state, uint8_t form) {
    keyring_key *found = NULL;
    for (uint32_t index = 0; index < keyring_keys_held(state); index++) {
        keyring_key *row = &state->rows[index];
        if (row->form != form || row->action != KEYRING_REMOVED || keyring_ever_stale(row)) continue;
        if (found == NULL || row->changed_seq < found->changed_seq) found = row;
    }
    return found;
}

static keyring_key *new_row(keyring_keys *state, const keyring_key_changed *event) {
    keyring_key *row = NULL;
    uint32_t same = 0;
    if (event->action == KEYRING_MISSING_AT_START) return NULL;
    for (uint32_t index = 0; index < keyring_keys_held(state); index++) {
        if (state->rows[index].form == event->form) same++;
    }
    if (same < KEYS_OF_ONE_FORM && state->count < KEYRING_KEYS_MOST) {
        row = &state->rows[state->count];
        state->count++;
    } else {
        row = longest_removed(state, event->form);
    }
    if (row == NULL) return NULL;
    memset(row, 0, sizeof *row);
    row->key = event->key;
    row->form = event->form;
    return row;
}

static bool change_good(const keyring_key_changed *event, uint32_t tail_bytes) {
    if (event->name_bytes > KEYRING_NAME_HELD_MOST || tail_bytes != event->name_bytes) return false;
    return event->seal_key == KEYRING_KEY_OF_INSTALLATION || event->seal_key == event->whose;
}

static void write_change(keyring_key *row, const ev_head *head, const keyring_key_changed *event, const unsigned char *name) {
    row->changed_us = head->time_us;
    row->changed_seq = head->seq;
    memcpy(row->fingerprint, event->fingerprint, sizeof row->fingerprint);
    row->person = event->person;
    row->version = event->action == KEYRING_MISSING_AT_START ? 0u : event->version;
    if (row->version > row->newest) row->newest = row->version;
    row->whose = event->whose;
    row->seal_key = event->seal_key;
    row->name_bytes = core_at_most_u8(event->name_bytes, KEYRING_NAME_HELD_MOST);
    row->name_held = event->name_held;
    row->seal_version = event->seal_version;
    row->action = event->action;
    row->copies = 0;
    row->in_book = 0;
    memset(row->name, 0, sizeof row->name);
    memcpy(row->name, name, event->name_bytes);
}

static bool told_late(const keyring_key *row, const keyring_key_changed *event) {
    return event->action != KEYRING_MISSING_AT_START && event->version != 0u && event->version <= row->version;
}

void keyring_keys_on_key_changed(keyring_keys *state, const ev_head *head, const keyring_key_changed *event, ev_bytes tail) {
    keyring_key *row = row_of(state, event->key);
    uint8_t stale = 0;
    if (!change_good(event, tail.len)) return;
    if (row == NULL) row = new_row(state, event);
    if (row == NULL || row->form != event->form) return;
    if (told_late(row, event)) {
        if (!keyring_remember_late(row, head, event, state->taken_out)) return;
        keyring_spread_mark(state, event->fingerprint, state->taken_out);
    } else {
        stale = keyring_stale_after(state, row, event, tail.bytes);
        write_change(row, head, event, tail.bytes);
        if (keyring_without_value(row)) return;
        row->stale = stale;
        keyring_remember_value(row);
    }
    keyring_spread_mark(state, row->fingerprint, row->stale);
}

void keyring_keys_on_key_used(keyring_keys *state, const ev_head *head, const keyring_key_used *event) {
    keyring_key *row = row_of(state, event->key);
    keyring_use *use = NULL;
    (void)head;
    if (row == NULL || event->place >= KEYRING_PLACES_MOST) return;
    use = &row->uses[event->place];
    use->times = event->times > UINT32_MAX - use->times ? UINT32_MAX : use->times + event->times;
    if (event->last_us < use->last_us || (event->last_us == use->last_us && event->version < use->version)) return;
    use->last_us = event->last_us;
    use->version = event->version;
}

void keyring_keys_on_key_stale(keyring_keys *state, const ev_head *head, const keyring_key_stale *event) {
    keyring_key *row = row_of(state, event->key);
    if (head->cause == 0u || row == NULL || row->version != event->version) return;
    keyring_mark_values(row, event->why);
}

void keyring_keys_on_removed(keyring_keys *state, const ev_head *head, const keyring_opener_removed *event) {
    if (head->cause == 0u || event->why == KEYRING_REPLACED || event->why <= state->taken_out) return;
    state->taken_out = event->why;
}

void keyring_keys_on_locked(keyring_keys *state, const ev_head *head, const keyring_book_locked *event) {
    if (!keyring_book_takes(&state->book, event)) return;
    keyring_book_on_locked(&state->book, head, event);
    for (uint32_t index = 0; index < keyring_keys_held(state); index++) {
        if (state->rows[index].form == KEYRING_KEY) state->rows[index].in_book = 1;
    }
}

void keyring_keys_on_copied(keyring_keys *state, const ev_head *head, const keyring_book_copied *event) {
    keyring_book_on_copied(&state->book, head, event);
    for (uint32_t index = 0; index < keyring_keys_held(state); index++) {
        keyring_key *row = &state->rows[index];
        if (row->in_book != 0u && row->copies < state->book.machine_count) row->copies = state->book.machine_count;
    }
}

keyring_safety keyring_safety_of(const keyring_key *key, const keyring_choice *choice) {
    uint32_t wanted = choice->copies_wanted == 0u ? 1u : choice->copies_wanted;
    if (keyring_without_value(key)) return KEYRING_NO_VALUE;
    if (key->form == KEYRING_LOGIN) return KEYRING_NOT_KNOWN;
    if (choice->alone != 0u) return KEYRING_ALONE_BY_CHOICE;
    return key->copies < wanted ? KEYRING_HERE_ONLY : KEYRING_COPIED;
}

keyring_start keyring_at_start(const keyring_keys *keys, uint16_t key, uint32_t version_in_book) {
    uint32_t place = place_of(keys, key);
    uint32_t known = place < keyring_keys_held(keys) ? keys->rows[place].version : 0u;
    if (known == version_in_book) return KEYRING_START_SAME;
    return known > version_in_book ? KEYRING_START_MISSING : KEYRING_START_FOUND;
}

bool keyring_say_stale(const keyring_keys *keys, const keyring_leaver *leaver, ev_out *out) {
    for (uint32_t index = 0; index < keyring_keys_held(keys); index++) {
        const keyring_key *row = &keys->rows[index];
        keyring_key_stale stale = {.version = row->version, .key = row->key, .opener = leaver->opener, .why = leaver->why};
        bool left_before = keyring_without_value(row) && row->changed_seq < leaver->since_seq;
        if (leaver->form != 0u && row->form != leaver->form) continue;
        if (left_before || keyring_all_stale(row, leaver->why)) continue;
        if (!keyring_emit_key_stale(out, &stale)) return false;
    }
    return true;
}
