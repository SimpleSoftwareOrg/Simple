#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static void owner_lengths(const money_owners_set *event, uint8_t *lengths) {
    lengths[0] = event->email_1_bytes;
    lengths[1] = event->email_2_bytes;
    lengths[2] = event->email_3_bytes;
    lengths[3] = event->email_4_bytes;
}

static bool fixed_holds(const money_owners_set *event, ev_bytes tail) {
    if (event->count > MONEY_OWNERS_MAX || (tail.bytes == NULL && tail.len != 0u)) return false;
    for (uint32_t index = 0; index < sizeof event->reserved; index++) {
        if (event->reserved[index] != 0u) return false;
    }
    return true;
}

static bool length_holds(bool listed, uint8_t length) {
    if (!listed) return length == 0u;
    return length >= MONEY_OWNER_EMAIL_MIN && length <= MONEY_OWNER_EMAIL_MAX;
}

static bool owners_hold(const money_owners_set *event, const uint8_t *lengths, ev_bytes tail) {
    uint32_t sum = 0;
    if (!fixed_holds(event, tail)) return false;
    for (uint32_t index = 0; index < MONEY_OWNERS_MAX; index++) {
        if (!length_holds(index < event->count, lengths[index])) return false;
        sum += lengths[index];
    }
    return sum == tail.len;
}

static void replace_owners(money_venue_owners *owners, const uint8_t *lengths, ev_bytes tail) {
    uint32_t place = 0;
    memset(&owners->email[0][0], 0, sizeof owners->email);
    for (uint32_t index = 0; index < MONEY_OWNERS_MAX; index++) {
        owners->length[index] = lengths[index];
        if (lengths[index] > 0u) memcpy(owners->email[index], tail.bytes + place, lengths[index]);
        place += lengths[index];
    }
}

void money_venue_apply_owners_set(money_venue_venue *state, const money_owners_set *event, ev_bytes tail) {
    uint8_t lengths[MONEY_OWNERS_MAX];
    owner_lengths(event, lengths);
    if (!owners_hold(event, lengths, tail)) {
        if (state->people.n_rejected < UINT32_MAX) state->people.n_rejected++;
        return;
    }
    state->owners.held = 1;
    state->owners.count = event->count;
    replace_owners(&state->owners, lengths, tail);
}
