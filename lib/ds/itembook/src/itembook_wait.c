#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/src/itembook_internal.h"

enum { WAITER_SHIFT = 16, OTHER_MASK = 0xFFFF };

typedef struct walk {
    const itembook *book;
    uint32_t last;
} walk;

static uint32_t first_from(const itembook_state *state, uint32_t pair) {
    uint32_t first = 0;
    uint32_t end = state->pair_count;
    while (first < end) {
        uint32_t middle = first + (end - first) / 2u;
        if (state->pairs[middle] < pair) {
            first = middle + 1u;
        } else {
            end = middle;
        }
    }
    return first;
}

static bool is_pair_of(const itembook_state *state, uint32_t index, uint32_t waiter) {
    return index < state->pair_count && state->pairs[index] >> WAITER_SHIFT == waiter;
}

static void reach(walk *way, uint32_t slot) {
    itembook_row *rows = way->book->rows;
    if (rows[slot].walk != 0 || slot == way->last) return;
    rows[way->last].walk = slot + 1u;
    way->last = slot;
}

static uint32_t next_in_tree(const itembook_row *rows, uint32_t slot, uint32_t top) {
    if (rows[slot].first_child != 0) return rows[slot].first_child - 1u;
    while (slot != top && rows[slot].next_sibling == 0) slot = rows[slot].parent - 1u;
    return slot == top ? top : rows[slot].next_sibling - 1u;
}

static void reach_tree(walk *way, uint32_t top) {
    uint32_t slot = top;
    do {
        reach(way, slot);
        slot = next_in_tree(way->book->rows, slot, top);
    } while (slot != top);
}

static void reach_from(walk *way, uint32_t slot) {
    const itembook_state *state = way->book->state;
    uint32_t parent = way->book->rows[slot].parent;
    if (parent != 0) reach(way, parent - 1u);
    for (uint32_t index = first_from(state, slot << WAITER_SHIFT); is_pair_of(state, index, slot); index++) {
        reach_tree(way, state->pairs[index] & OTHER_MASK);
    }
}

static void forget_walk(itembook_row *rows, uint32_t first) {
    uint32_t slot = first;
    while (rows[slot].walk != 0) {
        uint32_t next = rows[slot].walk - 1u;
        rows[slot].walk = 0;
        slot = next;
    }
}

static bool makes_ring(const itembook *book, uint32_t waiter, uint32_t other) {
    walk way = {.book = book, .last = other};
    uint32_t slot = other;
    reach_tree(&way, other);
    reach_from(&way, slot);
    while (slot != waiter && book->rows[slot].walk != 0) {
        slot = book->rows[slot].walk - 1u;
        reach_from(&way, slot);
    }
    forget_walk(book->rows, other);
    return slot == waiter;
}

static itembook_rc add_pair(const itembook *book, uint32_t waiter, uint32_t other) {
    itembook_state *state = book->state;
    uint32_t pair = waiter << WAITER_SHIFT | other;
    uint32_t index = first_from(state, pair);
    if (index < state->pair_count && state->pairs[index] == pair) return ITEMBOOK_WAITS_ALREADY;
    if (makes_ring(book, waiter, other)) return ITEMBOOK_RING;
    if (state->pair_count == ITEMBOOK_PAIRS_MOST) return ITEMBOOK_PAIRS_FULL;
    memmove(&state->pairs[index + 1u], &state->pairs[index], (state->pair_count - index) * sizeof state->pairs[0]);
    state->pairs[index] = pair;
    state->pair_count++;
    return ITEMBOOK_APPLIED;
}

static itembook_rc drop_pair(itembook_state *state, uint32_t pair) {
    uint32_t index = first_from(state, pair);
    if (index == state->pair_count || state->pairs[index] != pair) return ITEMBOOK_DOES_NOT_WAIT;
    state->pair_count--;
    memmove(&state->pairs[index], &state->pairs[index + 1u], (state->pair_count - index) * sizeof state->pairs[0]);
    state->pairs[state->pair_count] = 0;
    return ITEMBOOK_APPLIED;
}

void itembook_drop_pairs(itembook_state *state, uint32_t slot) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < state->pair_count; index++) {
        uint32_t pair = state->pairs[index];
        if (pair >> WAITER_SHIFT == slot || (pair & OTHER_MASK) == slot) continue;
        state->pairs[kept] = pair;
        kept++;
    }
    memset(&state->pairs[kept], 0, (state->pair_count - kept) * sizeof state->pairs[0]);
    state->pair_count = kept;
}

itembook_rc itembook_needs(const itembook *book, const itembook_need *fact) {
    uint32_t waiter = itembook_slot_of(book, &fact->item);
    uint32_t other = itembook_slot_of(book, &fact->other);
    if (waiter == ITEMBOOK_NONE || other == ITEMBOOK_NONE) return ITEMBOOK_NO_SUCH_ITEM;
    if (book->rows[waiter].how != ITEMBOOK_OPEN || book->rows[other].how != ITEMBOOK_OPEN) return ITEMBOOK_ITEM_CLOSED;
    return fact->waits ? add_pair(book, waiter, other) : drop_pair(book->state, waiter << WAITER_SHIFT | other);
}

bool itembook_waits(const itembook *book, const itembook_key *key) {
    uint32_t slot = itembook_slot_of(book, key);
    while (slot != ITEMBOOK_NONE) {
        uint32_t parent = book->rows[slot].parent;
        if (is_pair_of(book->state, first_from(book->state, slot << WAITER_SHIFT), slot)) return true;
        slot = parent == 0 ? ITEMBOOK_NONE : parent - 1u;
    }
    return false;
}
