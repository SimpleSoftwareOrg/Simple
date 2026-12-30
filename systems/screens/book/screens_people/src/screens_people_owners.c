#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcontract/evsource.h"
#include "systems/screens/book/screens_people/src/screens_people_glue.h"

static void owner_lengths(const people_owners_seeded *event, uint8_t *lengths) {
    const uint8_t given[SCREENS_PEOPLE_OWNERS] = {event->email_1_bytes, event->email_2_bytes, event->email_3_bytes, event->email_4_bytes};
    memcpy(lengths, given, sizeof given);
}

static bool length_ok(uint32_t length) {
    return length >= SCREENS_PEOPLE_OWNER_EMAIL_MIN && length <= SCREENS_PEOPLE_TEXT;
}

static bool fixed_holds(const people_owners_seeded *event, ev_bytes tail) {
    if (event->count > SCREENS_PEOPLE_OWNERS || (tail.bytes == NULL && tail.len != 0u)) return false;
    for (uint32_t index = 0; index < sizeof event->reserved; index++) {
        if (event->reserved[index] != 0u) return false;
    }
    return true;
}

static bool owners_hold(const people_owners_seeded *event, const uint8_t *lengths, ev_bytes tail) {
    uint32_t sum = 0;
    if (!fixed_holds(event, tail)) return false;
    for (uint32_t index = 0; index < SCREENS_PEOPLE_OWNERS; index++) {
        bool listed = index < event->count;
        if (listed && !length_ok(lengths[index])) return false;
        if (!listed && lengths[index] != 0u) return false;
        sum += lengths[index];
    }
    return sum == tail.len;
}

static void replace_owners(screens_people_book *state, const people_owners_seeded *event, const uint8_t *lengths, ev_bytes tail) {
    uint32_t place = 0;
    memset(&state->owners[0][0], 0, sizeof state->owners);
    memset(state->owner_bytes, 0, sizeof state->owner_bytes);
    state->owner_count = event->count;
    for (uint32_t index = 0; index < event->count && index < SCREENS_PEOPLE_OWNERS; index++) {
        state->owner_bytes[index] = lengths[index];
        memcpy(state->owners[index], tail.bytes + place, lengths[index]);
        place += lengths[index];
    }
}

void screens_people_book_on_owners_seeded(screens_people_book *state, const ev_head *head, const people_owners_seeded *event,
                                       ev_bytes tail) {
    uint8_t lengths[SCREENS_PEOPLE_OWNERS];
    owner_lengths(event, lengths);
    if (!owners_hold(event, lengths, tail)) {
        if (state->unapplied < UINT32_MAX) state->unapplied++;
        return;
    }
    if (state->owners_held != 0u && ev_source_seq(head) < state->owners_seq) return;
    state->owners_held = 1;
    state->owners_seq = ev_source_seq(head);
    replace_owners(state, event, lengths, tail);
}
