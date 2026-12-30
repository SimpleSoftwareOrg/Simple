#include <string.h>

#include "lib/drv/personkeys/src/personkeys_parts.h"

enum { SECONDS_PER_DAY = 86400 };

uint32_t personkeys_day(uint64_t now_seconds) {
    uint64_t day = now_seconds / SECONDS_PER_DAY;
    if (day >= UINT16_MAX) return UINT16_MAX;
    if (day == 0u || now_seconds % SECONDS_PER_DAY != 0u) day++;
    return day & UINT16_MAX;
}

bool personkeys_waits(const personkeys_row *row) { return row->owner[0] == PERSONSEAL_OF_WAITING; }

bool personkeys_passed(const personkeys *store, personkeys_owner owner) {
    return owner.sort == PERSONSEAL_OF_WAITING && owner.number > 0u && owner.number <= store->last_waiting;
}

static void forget_or_date(personkeys *store, size_t place, uint64_t now_seconds) {
    personkeys_row *row = &store->book.rows[place];
    uint32_t day = personkeys_number(row->day, sizeof row->day);
    if (day == 0u) {
        personkeys_number_put(row->day, sizeof row->day, personkeys_day(now_seconds));
        store->settled = false;
    } else if (now_seconds / SECONDS_PER_DAY >= day + PERSONKEYS_KEPT_DAYS) {
        personkeys_drop(store, place);
        store->settled = false;
    }
}

void personkeys_forget_due(personkeys *store, uint64_t now_seconds) {
    for (size_t place = store->count; place > 0u && personkeys_waits(&store->book.rows[place - 1u]); place--) {
        if (store->book.rows[place - 1u].versions == 0u) forget_or_date(store, place - 1u, now_seconds);
    }
}

void personkeys_forget_unlisted(personkeys *store, size_t listed) {
    const personkeys_gone *names = store->list.rows;
    uint32_t last = personkeys_number(store->list.head.last_waiting, sizeof store->list.head.last_waiting);
    size_t left = listed;
    for (size_t place = store->count; place > 0u && personkeys_waits(&store->book.rows[place - 1u]); place--) {
        const uint8_t *owner = store->book.rows[place - 1u].owner;
        if (personkeys_owner_of(owner).number > last) continue;
        while (left > 0u && memcmp(names[left - 1u].owner, owner, PERSONKEYS_ID_BYTES) > 0) left--;
        if (left > 0u && memcmp(names[left - 1u].owner, owner, PERSONKEYS_ID_BYTES) == 0) continue;
        personkeys_drop(store, place - 1u);
        store->settled = false;
    }
}

uint32_t personkeys_erased(const personkeys *store) {
    uint32_t erased = store->last_waiting;
    for (size_t place = 0; place < store->count; place++) {
        const personkeys_row *row = &store->book.rows[place];
        if (personkeys_waits(row) && row->versions > 0u) erased--;
        if (!personkeys_waits(row) && row->versions == 0u) erased++;
    }
    return erased;
}
