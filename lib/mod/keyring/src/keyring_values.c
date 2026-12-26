#include <string.h>

#include "lib/mod/keyring/src/keyring_inner.h"

static const uint8_t no_fingerprint[KEYRING_FINGERPRINT_BYTES];

static bool same_fingerprint(const uint8_t *one, const uint8_t *other) {
    return memcmp(one, other, KEYRING_FINGERPRINT_BYTES) == 0;
}

static uint8_t worse(uint8_t one, uint8_t other) {
    return one > other ? one : other;
}

static uint32_t values_held(const keyring_key *row) {
    return row->value_count < KEYRING_VALUES_MOST ? row->value_count : KEYRING_VALUES_MOST;
}

static uint32_t value_place(const keyring_key *row, const uint8_t *fingerprint) {
    uint32_t place = 0;
    while (place < values_held(row) && !same_fingerprint(row->values[place].fingerprint, fingerprint)) place++;
    return place;
}

bool keyring_all_stale(const keyring_key *row, uint8_t why) {
    if (row->stale < why || (row->forgotten != 0u && row->forgotten_stale < why)) return false;
    for (uint32_t place = 0; place < values_held(row); place++) {
        if (row->values[place].stale < why) return false;
    }
    return true;
}

bool keyring_ever_stale(const keyring_key *row) {
    if (row->stale != 0u || row->forgotten_stale != 0u) return true;
    for (uint32_t place = 0; place < values_held(row); place++) {
        if (row->values[place].stale != 0u) return true;
    }
    return false;
}

void keyring_mark_values(keyring_key *row, uint8_t why) {
    row->stale = worse(row->stale, why);
    if (row->forgotten != 0u) row->forgotten_stale = worse(row->forgotten_stale, why);
    for (uint32_t place = 0; place < values_held(row); place++) row->values[place].stale = worse(row->values[place].stale, why);
}

static bool may_have_held(const keyring_key *row, const keyring_key_changed *event, const unsigned char *name) {
    return row->key == event->key || (row->name_bytes == event->name_bytes && memcmp(row->name, name, event->name_bytes) == 0);
}

static uint8_t stale_under_any_key(const keyring_keys *keys, const keyring_key_changed *event, const unsigned char *name) {
    uint8_t why = 0;
    for (uint32_t index = 0; index < keyring_keys_held(keys); index++) {
        const keyring_key *row = &keys->rows[index];
        uint32_t place = value_place(row, event->fingerprint);
        if (place < values_held(row)) {
            why = worse(why, row->values[place].stale);
        } else if (may_have_held(row, event, name)) {
            why = worse(why, row->forgotten_stale);
        }
    }
    return why;
}

static bool below_the_highest(const keyring_key *row, const keyring_key_changed *event) {
    return event->version != 0u && event->version < row->newest;
}

uint8_t keyring_stale_after(const keyring_keys *keys, const keyring_key *row, const keyring_key_changed *event, const unsigned char *name) {
    bool newer = event->version > row->newest && !same_fingerprint(event->fingerprint, no_fingerprint);
    bool renewed = event->action == KEYRING_RENEWED && row->value_count != 0u;
    bool made_new = newer && (event->action == KEYRING_SET || renewed);
    uint8_t why = stale_under_any_key(keys, event, name);
    if (!made_new && (below_the_highest(row, event) || value_place(row, event->fingerprint) >= values_held(row))) why = worse(why, keys->taken_out);
    return newer && event->action == KEYRING_SET ? why : worse(why, row->stale);
}

static void forget_value(keyring_key *row, uint8_t why) {
    row->forgotten = 1;
    row->forgotten_stale = worse(row->forgotten_stale, why);
}

static bool make_room(keyring_key *row) {
    uint32_t place = 0;
    if (row->value_count < KEYRING_VALUES_MOST) return true;
    while (place < KEYRING_VALUES_MOST && row->values[place].stale != 0u) place++;
    if (place == KEYRING_VALUES_MOST) return false;
    memmove(&row->values[place], &row->values[place + 1u], (size_t)(KEYRING_VALUES_MOST - 1u - place) * sizeof row->values[0]);
    row->value_count = KEYRING_VALUES_MOST - 1;
    forget_value(row, 0);
    return true;
}

static void remember(keyring_key *row, const uint8_t *fingerprint, uint8_t why) {
    uint32_t place = value_place(row, fingerprint);
    if (same_fingerprint(fingerprint, no_fingerprint)) {
        forget_value(row, why);
    } else if (place < values_held(row)) {
        row->values[place].stale = worse(row->values[place].stale, why);
    } else if (make_room(row)) {
        memcpy(row->values[row->value_count].fingerprint, fingerprint, KEYRING_FINGERPRINT_BYTES);
        row->values[row->value_count].stale = why;
        row->value_count++;
    } else {
        forget_value(row, why);
    }
}

void keyring_remember_value(keyring_key *row) {
    remember(row, row->fingerprint, row->stale);
}

bool keyring_remember_late(keyring_key *row, const ev_head *head, const keyring_key_changed *event, uint8_t taken_out) {
    bool has_value = !keyring_without_value(row);
    bool told_twice = has_value && event->version == row->version && same_fingerprint(row->fingerprint, event->fingerprint);
    if (event->action == KEYRING_REMOVED || told_twice) return false;
    remember(row, event->fingerprint, taken_out);
    if (!has_value) row->changed_seq = head->seq;
    if (has_value && row->action == KEYRING_SET) return true;
    row->stale = worse(row->stale, taken_out);
    if (has_value) keyring_remember_value(row);
    return true;
}

static bool mark_known(keyring_key *row, const uint8_t *fingerprint, uint8_t why) {
    bool present = same_fingerprint(row->fingerprint, fingerprint);
    uint32_t place = value_place(row, fingerprint);
    bool raised = place < values_held(row) && row->values[place].stale < why;
    if (raised) row->values[place].stale = why;
    if (row->stale >= why || (!present && !(raised && row->action != KEYRING_SET))) return false;
    row->stale = why;
    if (!keyring_without_value(row)) keyring_remember_value(row);
    return true;
}

static uint64_t mark_under_every_key(keyring_keys *keys, const uint8_t *fingerprint, uint8_t why) {
    uint64_t marked = 0;
    if (same_fingerprint(fingerprint, no_fingerprint)) return 0;
    for (uint32_t index = 0; index < keyring_keys_held(keys); index++) {
        if (mark_known(&keys->rows[index], fingerprint, why)) marked |= UINT64_C(1) << index;
    }
    return marked;
}

void keyring_spread_mark(keyring_keys *keys, const uint8_t *fingerprint, uint8_t why) {
    uint64_t open = mark_under_every_key(keys, fingerprint, why);
    for (uint32_t index = 0; open != 0u; index = (index + 1u) % KEYRING_KEYS_MOST) {
        uint64_t bit = UINT64_C(1) << index;
        if ((open & bit) == 0u) continue;
        open &= ~bit;
        open |= mark_under_every_key(keys, keys->rows[index].fingerprint, why);
    }
}
