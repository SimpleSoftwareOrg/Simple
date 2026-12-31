#include <string.h>

#include "lib/drv/personkeys/src/personkeys_parts.h"
#include "mbedtls/platform_util.h"

enum { BYTE_BITS = 8 };

static const size_t HALF_DIVISOR = 2u;

uint32_t personkeys_number(const uint8_t *bytes, size_t width) {
    uint32_t number = 0;
    for (size_t place = 0; place < width; place++) number = (number << BYTE_BITS) | bytes[place];
    return number;
}

void personkeys_number_put(uint8_t *bytes, size_t width, uint32_t number) {
    uint32_t rest = number;
    for (size_t place = width; place > 0; place--) {
        bytes[place - 1u] = rest & UINT8_MAX;
        rest >>= BYTE_BITS;
    }
}

static void owner_put(uint8_t bytes[PERSONKEYS_ID_BYTES], personkeys_owner owner) {
    bytes[0] = owner.sort;
    personkeys_number_put(bytes + 1, sizeof owner.number, owner.number);
}

personkeys_owner personkeys_owner_of(const uint8_t bytes[PERSONKEYS_ID_BYTES]) {
    return (personkeys_owner){.number = personkeys_number(bytes + 1, sizeof(uint32_t)), .sort = bytes[0]};
}

size_t personkeys_place(const personkeys *store, personkeys_owner owner) {
    uint8_t wanted[PERSONKEYS_ID_BYTES];
    size_t first = 0;
    size_t end = store->count;
    owner_put(wanted, owner);
    while (first < end) {
        size_t middle = first + (end - first) / HALF_DIVISOR;
        if (memcmp(store->book.rows[middle].owner, wanted, sizeof wanted) < 0) {
            first = middle + 1u;
        } else {
            end = middle;
        }
    }
    return first;
}

bool personkeys_at(const personkeys *store, size_t place, personkeys_owner owner) {
    uint8_t wanted[PERSONKEYS_ID_BYTES];
    owner_put(wanted, owner);
    return place < store->count && memcmp(store->book.rows[place].owner, wanted, sizeof wanted) == 0;
}

const personkeys_row *personkeys_find(const personkeys *store, personkeys_owner owner) {
    size_t place = personkeys_place(store, owner);
    return personkeys_at(store, place, owner) ? &store->book.rows[place] : NULL;
}

bool personkeys_full(const personkeys *store, uint8_t sort) {
    personkeys_owner first = {.number = 1, .sort = sort};
    personkeys_owner next = {.number = 0, .sort = sort};
    next.sort++;
    return personkeys_place(store, next) - personkeys_place(store, first) >= PERSONKEYS_NUMBERS;
}

personkeys_row *personkeys_insert(personkeys *store, size_t place, personkeys_owner owner) {
    personkeys_row *row = &store->book.rows[place];
    memmove(row + 1, row, (store->count - place) * sizeof *row);
    memset(row, 0, sizeof *row);
    owner_put(row->owner, owner);
    store->count++;
    if (personkeys_waits(row) && owner.number > store->last_waiting) store->last_waiting = owner.number;
    return row;
}

void personkeys_drop(personkeys *store, size_t place) {
    personkeys_row *row = &store->book.rows[place];
    store->count--;
    memmove(row, row + 1, (store->count - place) * sizeof *row);
    mbedtls_platform_zeroize(&store->book.rows[store->count], sizeof *row);
}

static void date_put(personkeys *store, personkeys_row *row, uint32_t day) {
    if (personkeys_waits(row)) personkeys_number_put(row->day, sizeof row->day, day);
    store->settled = false;
}

personkeys_rc personkeys_bury(personkeys *store, personkeys_owner owner, uint32_t day) {
    size_t place = personkeys_place(store, owner);
    if (!personkeys_at(store, place, owner)) {
        if (personkeys_passed(store, owner)) return PERSONKEYS_OK;
        if (personkeys_full(store, owner.sort)) return PERSONKEYS_E_FULL;
        date_put(store, personkeys_insert(store, place, owner), day);
        return PERSONKEYS_OK;
    }
    personkeys_row *row = &store->book.rows[place];
    if (row->versions == 0u) return PERSONKEYS_OK;
    mbedtls_platform_zeroize(row->keys, sizeof row->keys);
    row->versions = 0;
    date_put(store, row, day);
    return PERSONKEYS_OK;
}
