#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/src/itembook_internal.h"

enum { CAUSE_SLOTS = ITEMBOOK_ROWS_MOST };

static uint32_t bucket_of_key(const itembook_key *key) {
    unsigned char bytes[sizeof *key];
    memcpy(bytes, key, sizeof bytes);
    return slotindex_of_bytes(bytes, sizeof bytes);
}

static uint32_t bucket_of_cause(uint64_t cause) {
    unsigned char bytes[sizeof cause];
    memcpy(bytes, &cause, sizeof bytes);
    return slotindex_of_bytes(bytes, sizeof bytes);
}

static bool has_key(const itembook *book, uint32_t slot, const itembook_key *key) {
    const itembook_key *own;
    if (slot >= CAUSE_SLOTS) return false;
    own = &book->rows[slot].item.key;
    return own->seq == key->seq && own->cluster == key->cluster && own->epoch == key->epoch;
}

uint32_t itembook_slot_of(const itembook *book, const itembook_key *key) {
    const slotindex *index = &book->state->index;
    uint32_t slot = slotindex_first(index, bucket_of_key(key));
    while (slot != ITEMBOOK_NONE && !has_key(book, slot, key)) slot = slotindex_next(index, slot);
    return slot;
}

uint32_t itembook_slot_of_cause(const itembook *book, uint64_t cause) {
    const slotindex *index = &book->state->index;
    uint32_t slot = slotindex_first(index, bucket_of_cause(cause));
    for (; slot != ITEMBOOK_NONE; slot = slotindex_next(index, slot)) {
        if (slot >= CAUSE_SLOTS && book->rows[slot - CAUSE_SLOTS].item.cause == cause) return slot - CAUSE_SLOTS;
    }
    return ITEMBOOK_NONE;
}

void itembook_list(const itembook *book, uint32_t slot) {
    const itembook_item *item = &book->rows[slot].item;
    slotindex_add(&book->state->index, bucket_of_key(&item->key), slot);
    if (item->cause != 0) slotindex_add(&book->state->index, bucket_of_cause(item->cause), CAUSE_SLOTS + slot);
}

void itembook_unlist_key(const itembook *book, uint32_t slot) {
    slotindex_drop(&book->state->index, bucket_of_key(&book->rows[slot].item.key), slot);
}

void itembook_unlist_cause(const itembook *book, uint32_t slot) {
    slotindex_drop(&book->state->index, bucket_of_cause(book->rows[slot].item.cause), CAUSE_SLOTS + slot);
}

const itembook_row *itembook_find(const itembook *book, const itembook_key *key) {
    uint32_t slot = itembook_slot_of(book, key);
    return slot == ITEMBOOK_NONE ? NULL : &book->rows[slot];
}
