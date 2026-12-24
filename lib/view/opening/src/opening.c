#include <stddef.h>
#include <string.h>

#include "lib/view/opening/opening.h"

_Static_assert(sizeof(opening_slot) == 72, "opening_slot layout");

static bool slot_alive(const opening_slot *slot, int64_t now_s) {
    return slot->state != OPENING_NONE && now_s < slot->until_s;
}

static bool key_fits(const opening_key *key) {
    return key->thing.len > 0 && key->thing.len <= OPENING_THING_BYTES;
}

static bool opening_slot_holds(const opening_slot *slot, const opening_key *key) {
    if (slot->person != key->person || slot->read != key->read || slot->thing_bytes != key->thing.len) return false;
    return memcmp(slot->thing, key->thing.ptr, key->thing.len) == 0;
}

static opening_slot *slot_of_key(opening_slot *slots, const opening_key *key, int64_t now_s) {
    for (size_t index = 0; index < OPENING_SLOTS; index++) {
        if (slot_alive(&slots[index], now_s) && opening_slot_holds(&slots[index], key)) return &slots[index];
    }
    return NULL;
}

static opening_slot *opening_free_slot(opening_slot *slots, int64_t now_s) {
    for (size_t index = 0; index < OPENING_SLOTS; index++) {
        if (!slot_alive(&slots[index], now_s)) return &slots[index];
    }
    return NULL;
}

static void slot_fill(opening_slot *slot, const opening_key *key, uint64_t number, int64_t now_s) {
    if (key->thing.len > OPENING_THING_BYTES) return;
    *slot = (opening_slot){.number = number, .until_s = now_s + OPENING_LIFE_S, .person = key->person, .read = key->read,
                           .state = OPENING_ASKED, .thing_bytes = (uint8_t)key->thing.len};
    memcpy(slot->thing, key->thing.ptr, key->thing.len);
}

uint64_t opening_ask(opening_slot *slots, const opening_key *key, uint64_t number, int64_t now_s) {
    if (number == 0 || !key_fits(key) || now_s > INT64_MAX - OPENING_LIFE_S) return 0;
    opening_slot *slot = slot_of_key(slots, key, now_s);
    if (slot == NULL) slot = opening_free_slot(slots, now_s);
    if (slot == NULL) return 0;
    slot_fill(slot, key, number, now_s);
    return number;
}

void opening_answered(opening_slot *slots, uint64_t number, bool stored, int64_t now_s) {
    for (size_t index = 0; index < OPENING_SLOTS; index++) {
        opening_slot *slot = &slots[index];
        if (slot->number != number || slot->state != OPENING_ASKED || !slot_alive(slot, now_s)) continue;
        slot->state = stored ? OPENING_STORED : OPENING_REFUSED;
    }
}

uint8_t opening_take(opening_slot *slots, const opening_key *key, int64_t now_s) {
    if (!key_fits(key)) return OPENING_NONE;
    opening_slot *slot = slot_of_key(slots, key, now_s);
    if (slot == NULL) return OPENING_NONE;
    uint8_t state = slot->state;
    if (state != OPENING_ASKED) *slot = (opening_slot){0};
    return state;
}
