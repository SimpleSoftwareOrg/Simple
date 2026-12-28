#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcontract/evsource.h"
#include "systems/money/shared/money_venue/src/money_venue_part.h"

static void owner_lengths(const people_owners_seeded *event, uint8_t *lengths) {
    lengths[0] = event->email_1_bytes;
    lengths[1] = event->email_2_bytes;
    lengths[2] = event->email_3_bytes;
    lengths[3] = event->email_4_bytes;
}

static bool fixed_holds(const people_owners_seeded *event, ev_bytes tail) {
    if (event->count > PEOPLE_OWNERS_MAX || (tail.bytes == NULL && tail.len != 0u)) return false;
    for (uint32_t index = 0; index < sizeof event->reserved; index++) {
        if (event->reserved[index] != 0u) return false;
    }
    return true;
}

static bool length_holds(bool listed, uint8_t length) {
    if (!listed) return length == 0u;
    return length >= PEOPLE_OWNER_EMAIL_MIN && length <= PEOPLE_EMAIL_MAX;
}

static bool owners_hold(const people_owners_seeded *event, const uint8_t *lengths, ev_bytes tail) {
    uint32_t sum = 0;
    if (!fixed_holds(event, tail)) return false;
    for (uint32_t index = 0; index < PEOPLE_OWNERS_MAX; index++) {
        if (!length_holds(index < event->count, lengths[index])) return false;
        sum += lengths[index];
    }
    return sum == tail.len;
}

static void replace_owners(money_venue_owners *owners, const uint8_t *lengths, ev_bytes tail) {
    uint32_t place = 0;
    memset(&owners->email[0][0], 0, sizeof owners->email);
    for (uint32_t index = 0; index < PEOPLE_OWNERS_MAX; index++) {
        owners->length[index] = lengths[index];
        if (lengths[index] > 0u) memcpy(owners->email[index], tail.bytes + place, lengths[index]);
        place += lengths[index];
    }
}

void money_venue_apply_owners_seeded(money_venue_venue *state, const ev_head *head, const people_owners_seeded *event,
                                     ev_bytes tail) {
    uint8_t lengths[PEOPLE_OWNERS_MAX];
    owner_lengths(event, lengths);
    if (!owners_hold(event, lengths, tail)) {
        if (state->people.n_rejected < UINT32_MAX) state->people.n_rejected++;
        return;
    }
    if (state->owners.held != 0u && ev_source_seq(head) < state->owners.source) return;
    state->owners.held = 1;
    state->owners.count = event->count;
    state->owners.source = ev_source_seq(head);
    replace_owners(&state->owners, lengths, tail);
}
