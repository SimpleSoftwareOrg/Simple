#include <string.h>

#include "lib/drv/personkeys/src/personkeys_parts.h"

static bool zero(const uint8_t *bytes, size_t length) {
    uint8_t seen = 0;
    for (size_t place = 0; place < length; place++) seen |= bytes[place];
    return seen == 0u;
}

static personkeys_owner owner_of(const uint8_t *bytes) {
    return (personkeys_owner){.number = personkeys_number(bytes + 1, sizeof(uint32_t)), .sort = bytes[0]};
}

static bool ascending(const uint8_t *before, const uint8_t *after) {
    return memcmp(before, after, PERSONKEYS_ID_BYTES) < 0;
}

static bool digests_sound(const personkeys_digest_key *digests) {
    uint32_t first = personkeys_number(digests[0].number, sizeof digests[0].number);
    uint32_t second = personkeys_number(digests[1].number, sizeof digests[1].number);
    if (first == 0u || !zero(digests[0].spare, sizeof digests[0].spare)) return false;
    if (!zero(digests[1].spare, sizeof digests[1].spare)) return false;
    return second == 0u ? zero(digests[1].key, sizeof digests[1].key) : second > first;
}

static bool row_sound(const personkeys_row *row) {
    if (row->versions > PERSONKEYS_VERSIONS || !zero(row->spare, sizeof row->spare)) return false;
    size_t unused = PERSONKEYS_VERSIONS - row->versions;
    return unused == 0u || zero(row->keys[row->versions], unused * sizeof row->keys[0]);
}

static bool installation_sound(const personkeys_row *row) {
    personkeys_owner owner = owner_of(row->owner);
    return owner.sort == PERSONSEAL_OF_PERSON && owner.number == 0u && row->versions > 0u && row_sound(row);
}

static bool sorts_fit(const personkeys *store) {
    for (uint8_t sort = 1; sort <= PERSONKEYS_SORTS; sort++) {
        personkeys_owner first = {.number = 1, .sort = sort};
        personkeys_owner next = {.number = 0, .sort = sort};
        next.sort++;
        if (personkeys_place(store, next) - personkeys_place(store, first) > PERSONKEYS_NUMBERS) return false;
    }
    return true;
}

bool personkeys_book_sound(const personkeys *store) {
    const personkeys_row *rows = store->book.rows;
    if (store->count == 0u || !digests_sound(store->book.digests) || !installation_sound(&rows[0])) return false;
    for (size_t place = 1; place < store->count; place++) {
        if (!ascending(rows[place - 1u].owner, rows[place].owner)) return false;
        if (!personkeys_owner_ok(owner_of(rows[place].owner)) || !row_sound(&rows[place])) return false;
    }
    return sorts_fit(store);
}

bool personkeys_list_sound(const personkeys *store, size_t count) {
    const personkeys_gone *rows = store->list.rows;
    for (size_t place = 0; place < count; place++) {
        if (place > 0u && !ascending(rows[place - 1u].owner, rows[place].owner)) return false;
        if (!personkeys_owner_ok(owner_of(rows[place].owner))) return false;
        if (!zero(rows[place].spare, sizeof rows[place].spare)) return false;
    }
    return true;
}
