#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/personkeys/src/personkeys_parts.h"
#include "mbedtls/platform_util.h"

static uint32_t number_of(const personkeys_digest_key *digest) {
    return personkeys_number(digest->number, sizeof digest->number);
}

static bool mark_make(const personkeys_digest_key *key, core_str_t address, personkeys_marks *marks) {
    personkeys_mark *mark = &marks->mark[marks->count];
    uint32_t number = number_of(key);
    if (number == 0u) return true;
    if (!personseal_digest(key->key, address, mark->digest) || !core_narrow_u16(number, &mark->number)) return false;
    marks->count++;
    return true;
}

personkeys_rc personkeys_digests(personkeys *store, core_str_t address, personkeys_marks *marks) {
    if (marks == NULL) return PERSONKEYS_E_ARG;
    memset(marks, 0, sizeof *marks);
    if (store == NULL || !store->open) return PERSONKEYS_E_SHUT;
    if (personkeys_settle(store) != PERSONKEYS_OK) return PERSONKEYS_E_FILE;
    const personkeys_digest_key *keys = store->book.digests;
    return mark_make(&keys[1], address, marks) && mark_make(&keys[0], address, marks) ? PERSONKEYS_OK : PERSONKEYS_E_ARG;
}

personkeys_rc personkeys_digest_begin(personkeys *store, uint32_t lowest) {
    if (store == NULL || !store->open) return PERSONKEYS_E_SHUT;
    if (personkeys_settle(store) != PERSONKEYS_OK) return PERSONKEYS_E_FILE;
    personkeys_digest_key *keys = store->book.digests;
    if (number_of(&keys[1]) > 0u) return PERSONKEYS_HELD;
    uint32_t next = number_of(&keys[0]) + 1u;
    if (next < lowest) next = lowest;
    if (next > UINT16_MAX) return PERSONKEYS_E_FULL;
    bool drawn = personkeys_draw(store, keys[1].key, sizeof keys[1].key);
    personkeys_number_put(keys[1].number, sizeof keys[1].number, next);
    if (drawn && personkeys_book_save(store)) return PERSONKEYS_OK;
    mbedtls_platform_zeroize(&keys[1], sizeof keys[1]);
    return drawn ? PERSONKEYS_E_FILE : PERSONKEYS_E_RANDOM;
}

personkeys_rc personkeys_digest_end(personkeys *store) {
    if (store == NULL || !store->open) return PERSONKEYS_E_SHUT;
    personkeys_digest_key *keys = store->book.digests;
    if (number_of(&keys[1]) > 0u) {
        memcpy(&keys[0], &keys[1], sizeof keys[0]);
        mbedtls_platform_zeroize(&keys[1], sizeof keys[1]);
        store->settled = false;
    }
    return personkeys_settle(store);
}
