#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/src/itembook_internal.h"

static uint32_t bucket_of_key(const itembook_key *key) {
    unsigned char bytes[sizeof *key];
    memcpy(bytes, key, sizeof bytes);
    return slotindex_of_bytes(bytes, sizeof bytes);
}

bool itembook_same_key(const itembook_key *left, const itembook_key *right) {
    return left->seq == right->seq && left->cluster == right->cluster && left->epoch == right->epoch;
}

static bool has_key(const itembook *book, uint32_t slot, const itembook_key *key) {
    if (slot >= ITEMBOOK_ROWS_MOST) return false;
    return itembook_same_key(&book->rows[slot].item.key, key);
}

uint32_t itembook_slot_of(const itembook *book, const itembook_key *key) {
    const slotindex *index = &book->state->index;
    uint32_t slot = slotindex_first(index, bucket_of_key(key));
    while (slot != ITEMBOOK_NONE && !has_key(book, slot, key)) slot = slotindex_next(index, slot);
    return slot;
}

void itembook_list_key(const itembook *book, uint32_t slot) {
    slotindex_add(&book->state->index, bucket_of_key(&book->rows[slot].item.key), slot);
}

void itembook_unlist_key(const itembook *book, uint32_t slot) {
    slotindex_drop(&book->state->index, bucket_of_key(&book->rows[slot].item.key), slot);
}

const itembook_row *itembook_find(const itembook *book, const itembook_key *key) {
    uint32_t slot = itembook_slot_of(book, key);
    return slot == ITEMBOOK_NONE ? NULL : &book->rows[slot];
}
