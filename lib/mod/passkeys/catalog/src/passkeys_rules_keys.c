#include <string.h>

#include "lib/mod/passkeys/catalog/passkeys_rules.h"

enum { DAY_SECONDS = 86400, SECOND_MICROS = 1000000 };

uint32_t passkeys_keys_held(const passkeys_keys *keys) {
    return keys->count < PASSKEYS_KEYS_MOST ? keys->count : PASSKEYS_KEYS_MOST;
}

const passkeys_key *passkeys_key_of(const passkeys_keys *keys, uint32_t key) {
    uint32_t count = passkeys_keys_held(keys);
    if (key == 0u) return NULL;
    for (uint32_t index = 0; index < count; index++) {
        if (keys->rows[index].key == key) return &keys->rows[index];
    }
    return NULL;
}

uint32_t passkeys_count_of(const passkeys_keys *keys, uint32_t person) {
    uint32_t count = passkeys_keys_held(keys);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (keys->rows[index].person == person) found++;
    }
    return found;
}

static bool id_known(const passkeys_keys *keys, passkeys_id key_id) {
    uint32_t count = passkeys_keys_held(keys);
    for (uint32_t index = 0; index < count; index++) {
        const passkeys_key *row = &keys->rows[index];
        if (row->id_bytes == key_id.length && memcmp(row->key_id, key_id.bytes, key_id.length) == 0) return true;
    }
    return false;
}

bool passkeys_needs_second(const passkeys_keys *keys, passkeys_holder holder) {
    return holder.owner && passkeys_count_of(keys, holder.person) < PASSKEYS_OWNER_LEAST;
}

passkeys_answer passkeys_may_touch(const passkeys_keys *keys, passkeys_holder holder, passkeys_touch touch) {
    if (passkeys_count_of(keys, holder.person) == 0u) return PASSKEYS_HAS_NONE;
    if (touch == PASSKEYS_TOUCH_ADDS) return PASSKEYS_ALLOWED;
    return passkeys_needs_second(keys, holder) ? PASSKEYS_NEEDS_A_SECOND : PASSKEYS_ALLOWED;
}

passkeys_answer passkeys_may_add(const passkeys_keys *keys, uint32_t person, passkeys_id key_id) {
    if (key_id.length < PASSKEYS_ID_LEAST || key_id.length > PASSKEYS_ID_MOST) return PASSKEYS_ID_UNREADABLE;
    if (id_known(keys, key_id)) return PASSKEYS_ID_KNOWN;
    if (passkeys_count_of(keys, person) >= PASSKEYS_KEYS_PER_PERSON) return PASSKEYS_PERSON_FULL;
    return passkeys_keys_held(keys) < PASSKEYS_KEYS_MOST ? PASSKEYS_ALLOWED : PASSKEYS_ALL_FULL;
}

passkeys_answer passkeys_may_remove(const passkeys_keys *keys, passkeys_holder holder, uint32_t key) {
    const passkeys_key *row = passkeys_key_of(keys, key);
    uint32_t count = passkeys_count_of(keys, holder.person);
    if (row == NULL || row->person != holder.person) return PASSKEYS_NOT_THEIRS;
    if (count <= 1u) return PASSKEYS_IS_THE_LAST;
    return holder.owner && count <= PASSKEYS_OWNER_LEAST ? PASSKEYS_NEEDS_A_SECOND : PASSKEYS_ALLOWED;
}

uint32_t passkeys_day_of(int64_t time_us) {
    int64_t day = time_us / SECOND_MICROS / DAY_SECONDS;
    if (time_us < 0) return 0;
    return day < UINT16_MAX ? day & UINT16_MAX : UINT16_MAX;
}

uint32_t passkeys_refused_on(const passkeys_key *key, int64_t now_us) {
    return passkeys_day_of(now_us) > key->refused_day ? 0u : key->refused;
}
