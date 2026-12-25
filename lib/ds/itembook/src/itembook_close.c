#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/src/itembook_internal.h"

static void close_row(const itembook *book, itembook_row *row, const itembook_close *fact) {
    itembook_row *root = row;
    row->how = fact->how;
    row->other = fact->other;
    row->closed_ms = fact->time_ms;
    if (row->parent != 0) book->rows[row->parent - 1u].open_children--;
    while (root->parent != 0) root = &book->rows[root->parent - 1u];
    if (fact->time_ms > root->tree_closed_ms) root->tree_closed_ms = fact->time_ms;
}

itembook_rc itembook_closed(const itembook *book, const itembook_close *fact) {
    uint32_t slot = itembook_slot_of(book, &fact->item);
    itembook_row *row;
    if (slot == ITEMBOOK_NONE) return ITEMBOOK_NO_SUCH_ITEM;
    row = &book->rows[slot];
    if (row->how != ITEMBOOK_OPEN) return ITEMBOOK_ITEM_CLOSED;
    if (fact->how < ITEMBOOK_APPROVED || fact->how > ITEMBOOK_ALREADY_DONE) return ITEMBOOK_UNKNOWN_VALUE;
    if (row->open_children != 0) return ITEMBOOK_CHILD_IS_OPEN;
    if (fact->how == ITEMBOOK_DOUBLE) itembook_hand_over(book, slot, &fact->other);
    close_row(book, row, fact);
    itembook_end_cause(book, slot, &fact->version);
    itembook_drop_pairs(book->state, slot);
    itembook_end_work(book, slot);
    book->state->open--;
    return ITEMBOOK_APPLIED;
}

static bool leaves(const itembook_row *row, uint64_t now_ms) {
    if (row->item.key.seq == 0 || row->parent != 0 || row->how == ITEMBOOK_OPEN) return false;
    return now_ms > row->tree_closed_ms && now_ms - row->tree_closed_ms > ITEMBOOK_STAYS_MS;
}

static void free_row(const itembook *book, uint32_t slot) {
    itembook_unlist_key(book, slot);
    memset(&book->rows[slot], 0, sizeof book->rows[slot]);
    if (slot < book->state->first_free) book->state->first_free = slot;
}

static void take_leaf(const itembook *book, uint32_t slot) {
    uint32_t parent;
    while (book->rows[slot].first_child != 0) slot = book->rows[slot].first_child - 1u;
    parent = book->rows[slot].parent - 1u;
    book->rows[parent].first_child = book->rows[slot].next_sibling;
    free_row(book, slot);
}

static uint32_t take_tree(const itembook *book, uint32_t root) {
    uint32_t taken = 1;
    for (; book->rows[root].first_child != 0; taken++) take_leaf(book, root);
    free_row(book, root);
    return taken;
}

uint32_t itembook_sweep(const itembook *book, uint64_t now_ms) {
    uint32_t taken = 0;
    for (uint32_t slot = 0; slot < book->capacity; slot++) {
        if (leaves(&book->rows[slot], now_ms)) taken += take_tree(book, slot);
    }
    return taken;
}
