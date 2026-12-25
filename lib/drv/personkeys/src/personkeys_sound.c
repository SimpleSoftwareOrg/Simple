#include <string.h>

#include "lib/drv/personkeys/src/personkeys_parts.h"

static bool zero(const uint8_t *bytes, size_t length) {
    uint8_t seen = 0;
    for (size_t place = 0; place < length; place++) seen |= bytes[place];
    return seen == 0u;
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

static bool row_sound(const personkeys_row *row, bool old_form) {
    bool dated = !zero(row->day, sizeof row->day);
    if (dated && (old_form || !personkeys_waits(row) || row->versions > 0u)) return false;
    if (row->versions > PERSONKEYS_VERSIONS) return false;
    size_t unused = PERSONKEYS_VERSIONS - row->versions;
    return unused == 0u || zero(row->keys[row->versions], unused * sizeof row->keys[0]);
}

static bool installation_sound(const personkeys_row *row) {
    personkeys_owner owner = personkeys_owner_of(row->owner);
    return owner.sort == PERSONSEAL_OF_PERSON && owner.number == 0u && row->versions > 0u && row_sound(row, false);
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

static bool last_sound(const uint8_t *owner, const personkeys_head *head) {
    uint32_t last = personkeys_number(head->last_waiting, sizeof head->last_waiting);
    return owner[0] != PERSONSEAL_OF_WAITING || personkeys_owner_of(owner).number <= last;
}

bool personkeys_book_sound(const personkeys *store, bool old_form) {
    const personkeys_row *rows = store->book.rows;
    if (store->count == 0u || !digests_sound(store->book.digests) || !installation_sound(&rows[0])) return false;
    for (size_t place = 1; place < store->count; place++) {
        if (!ascending(rows[place - 1u].owner, rows[place].owner)) return false;
        if (!personkeys_owner_ok(personkeys_owner_of(rows[place].owner)) || !row_sound(&rows[place], old_form)) return false;
    }
    return sorts_fit(store) && (old_form || last_sound(rows[store->count - 1u].owner, &store->book.head));
}

static bool gone_sound(const personkeys_gone *gone, bool old_form) {
    bool dated = !zero(gone->day, sizeof gone->day);
    if (!personkeys_owner_ok(personkeys_owner_of(gone->owner))) return false;
    if (gone->lives == 0u && !dated) return true;
    return !old_form && gone->owner[0] == PERSONSEAL_OF_WAITING && (gone->lives == 0u || (gone->lives == 1u && !dated));
}

bool personkeys_list_sound(const personkeys *store, size_t count, bool old_form) {
    const personkeys_gone *rows = store->list.rows;
    for (size_t place = 0; place < count; place++) {
        if (place > 0u && !ascending(rows[place - 1u].owner, rows[place].owner)) return false;
        if (!gone_sound(&rows[place], old_form)) return false;
    }
    return old_form || count == 0u || last_sound(rows[count - 1u].owner, &store->list.head);
}
