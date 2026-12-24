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

static personkeys_rc next_version(personkeys *store, personkeys_row *row) {
    uint8_t *key = row->keys[row->versions];
    personkeys_rc result = PERSONKEYS_E_RANDOM;
    if (personkeys_draw(store, key, sizeof row->keys[0])) {
        row->versions++;
        if (personkeys_book_save(store)) return PERSONKEYS_OK;
        row->versions--;
        result = PERSONKEYS_E_FILE;
    }
    mbedtls_platform_zeroize(key, sizeof row->keys[0]);
    return result;
}

personkeys_rc personkeys_make(personkeys *store, personkeys_owner owner) {
    if (store == NULL || !store->open) return PERSONKEYS_E_SHUT;
    if (!personkeys_owner_ok(owner)) return PERSONKEYS_E_ARG;
    size_t place = personkeys_place(store, owner);
    if (personkeys_at(store, place, owner)) return already_there(store, &store->book.rows[place]);
    if (personkeys_full(store, owner.sort)) return PERSONKEYS_E_FULL;
    if (personkeys_settle(store) != PERSONKEYS_OK) return PERSONKEYS_E_FILE;
    personkeys_rc result = next_version(store, personkeys_insert(store, place, owner));
    if (result != PERSONKEYS_OK) personkeys_drop(store, place);
    return result;
}

personkeys_rc personkeys_change(personkeys *store, personkeys_owner owner) {
    if (store == NULL || !store->open) return PERSONKEYS_E_SHUT;
    size_t place = personkeys_place(store, owner);
    if (!personkeys_at(store, place, owner)) return PERSONKEYS_WRONG_KEY;
    personkeys_row *row = &store->book.rows[place];
    if (row->versions == 0u) return PERSONKEYS_ERASED;
    if (row->versions == PERSONKEYS_VERSIONS) return PERSONKEYS_E_FULL;
    if (personkeys_settle(store) != PERSONKEYS_OK) return PERSONKEYS_E_FILE;
    return next_version(store, row);
}

personkeys_rc personkeys_destroy(personkeys *store, personkeys_owner owner) {
    if (store == NULL || !store->open) return PERSONKEYS_E_SHUT;
    if (!personkeys_owner_ok(owner)) return PERSONKEYS_E_ARG;
    personkeys_rc result = personkeys_bury(store, owner);
    return result == PERSONKEYS_OK ? personkeys_settle(store) : result;
}

uint32_t personkeys_erasures(const personkeys *store) { return store == NULL ? 0u : store->erasures; }
