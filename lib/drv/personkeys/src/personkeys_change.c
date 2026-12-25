#include "lib/drv/personkeys/src/personkeys_parts.h"
#include "mbedtls/platform_util.h"

bool personkeys_owner_ok(personkeys_owner owner) {
    return owner.sort >= PERSONSEAL_OF_PERSON && owner.sort <= PERSONSEAL_OF_WAITING && owner.number > 0u;
}

bool personkeys_draw(const personkeys *store, uint8_t *bytes, size_t length) {
    const ports_random_t *random = &store->config.random;
    return random->ops->fill(random->ctx, bytes, length) == PORTS_RANDOM_OK;
}

static personkeys_rc already_there(personkeys *store, const personkeys_row *row) {
    if (row->versions == 0u) return PERSONKEYS_ERASED;
    return personkeys_settle(store) == PERSONKEYS_OK ? PERSONKEYS_HELD : PERSONKEYS_E_FILE;
}

static bool new_key_save(personkeys *store, const personkeys_row *row) {
    if (!personkeys_waits(row) || row->versions > 1u) return personkeys_book_save(store);
    store->settled = false;
    return personkeys_settle(store) == PERSONKEYS_OK;
}

static personkeys_rc next_version(personkeys *store, personkeys_row *row) {
    uint8_t *key = row->keys[row->versions];
    personkeys_rc result = PERSONKEYS_E_RANDOM;
    if (personkeys_draw(store, key, sizeof row->keys[0])) {
        row->versions++;
        if (new_key_save(store, row)) return PERSONKEYS_OK;
        row->versions--;
        result = PERSONKEYS_E_FILE;
    }
    mbedtls_platform_zeroize(key, sizeof row->keys[0]);
    return result;
}

static personkeys_rc make_new(personkeys *store, size_t place, personkeys_owner owner) {
    uint32_t last_waiting = store->last_waiting;
    if (personkeys_passed(store, owner)) return PERSONKEYS_ERASED;
    if (personkeys_full(store, owner.sort)) return PERSONKEYS_E_FULL;
    if (owner.sort != PERSONSEAL_OF_WAITING && personkeys_settle(store) != PERSONKEYS_OK) return PERSONKEYS_E_FILE;
    personkeys_rc result = next_version(store, personkeys_insert(store, place, owner));
    if (result == PERSONKEYS_OK) return result;
    personkeys_drop(store, place);
    store->last_waiting = last_waiting;
    return result;
}

personkeys_rc personkeys_make(personkeys *store, personkeys_owner owner, uint64_t now_seconds) {
    if (store == NULL || !store->open) return PERSONKEYS_E_SHUT;
    if (!personkeys_owner_ok(owner)) return PERSONKEYS_E_ARG;
    personkeys_forget_due(store, now_seconds);
    size_t place = personkeys_place(store, owner);
    if (personkeys_at(store, place, owner)) return already_there(store, &store->book.rows[place]);
    return make_new(store, place, owner);
}

personkeys_rc personkeys_change(personkeys *store, personkeys_owner owner) {
    if (store == NULL || !store->open) return PERSONKEYS_E_SHUT;
    size_t place = personkeys_place(store, owner);
    if (personkeys_passed(store, owner) && !personkeys_at(store, place, owner)) return PERSONKEYS_ERASED;
    if (!personkeys_at(store, place, owner)) return PERSONKEYS_WRONG_KEY;
    personkeys_row *row = &store->book.rows[place];
    if (row->versions == 0u) return PERSONKEYS_ERASED;
    if (row->versions == PERSONKEYS_VERSIONS) return PERSONKEYS_E_FULL;
    if (personkeys_settle(store) != PERSONKEYS_OK) return PERSONKEYS_E_FILE;
    return next_version(store, row);
}

personkeys_rc personkeys_destroy(personkeys *store, personkeys_owner owner, uint64_t now_seconds) {
    if (store == NULL || !store->open) return PERSONKEYS_E_SHUT;
    if (!personkeys_owner_ok(owner)) return PERSONKEYS_E_ARG;
    personkeys_forget_due(store, now_seconds);
    personkeys_rc result = personkeys_bury(store, owner, personkeys_day(now_seconds));
    return result == PERSONKEYS_OK ? personkeys_settle(store) : result;
}

uint32_t personkeys_erasures(const personkeys *store) { return store == NULL ? 0u : store->erasures; }
