#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/src/itembook_internal.h"

enum { WAITER_SHIFT = 16, OTHER_SHIFT = 1, OTHER_MASK = 0x7FFF, BY_DOUBLE = 1 };

_Static_assert(ITEMBOOK_ROWS_MOST == OTHER_MASK + 1, "a slot fits into its part of a pair");

typedef struct walk {
    const itembook *book;
    uint32_t last;
} walk;

static uint32_t pair_of(uint32_t waiter, uint32_t other) {
    return waiter << WAITER_SHIFT | other << OTHER_SHIFT;
}

static uint32_t other_of(uint32_t pair) {
    return pair >> OTHER_SHIFT & OTHER_MASK;
}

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

static bool same_pair(const itembook_state *state, uint32_t index, uint32_t pair) {
    return index < state->pair_count && state->pairs[index] >> OTHER_SHIFT == pair >> OTHER_SHIFT;
}

static bool reached(const walk *way, uint32_t slot) {
    return way->book->rows[slot].walk != 0 || slot == way->last;
}

static void reach(walk *way, uint32_t slot) {
    if (reached(way, slot)) return;
    way->book->rows[way->last].walk = slot + 1u;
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
    for (uint32_t index = first_from(state, pair_of(slot, 0)); is_pair_of(state, index, slot); index++) {
        reach_tree(way, other_of(state->pairs[index]));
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

static uint32_t reach_until(walk *way, uint32_t first, uint32_t wanted) {
    uint32_t slot = first;
    reach_tree(way, first);
    reach_from(way, slot);
    while (slot != wanted && way->book->rows[slot].walk != 0) {
        slot = way->book->rows[slot].walk - 1u;
        reach_from(way, slot);
    }
    return slot;
}

static bool makes_ring(const itembook *book, uint32_t waiter, uint32_t other) {
    walk way = {.book = book, .last = other};
    bool ring = reach_until(&way, other, waiter) == waiter;
    forget_walk(book->rows, other);
    return ring;
}

static itembook_rc add_pair(const itembook *book, uint32_t waiter, uint32_t other) {
    itembook_state *state = book->state;
    uint32_t pair = pair_of(waiter, other);
    uint32_t index = first_from(state, pair);
    if (same_pair(state, index, pair)) return ITEMBOOK_WAITS_ALREADY;
    if (makes_ring(book, waiter, other)) return ITEMBOOK_RING;
    if (state->pair_count == ITEMBOOK_PAIRS_MOST) return ITEMBOOK_PAIRS_FULL;
    memmove(&state->pairs[index + 1u], &state->pairs[index], (state->pair_count - index) * sizeof state->pairs[0]);
    state->pairs[index] = pair;
    state->pair_count++;
    return ITEMBOOK_APPLIED;
}

static itembook_rc drop_pair(itembook_state *state, uint32_t pair) {
    uint32_t index = first_from(state, pair);
    if (!same_pair(state, index, pair)) return ITEMBOOK_DOES_NOT_WAIT;
    state->pair_count--;
    memmove(&state->pairs[index], &state->pairs[index + 1u], (state->pair_count - index) * sizeof state->pairs[0]);
    state->pairs[state->pair_count] = 0;
    return ITEMBOOK_APPLIED;
}

void itembook_drop_pairs(itembook_state *state, uint32_t slot) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < state->pair_count; index++) {
        uint32_t pair = state->pairs[index];
        if (pair >> WAITER_SHIFT == slot || other_of(pair) == slot) continue;
        state->pairs[kept] = pair;
        kept++;
    }
    memset(&state->pairs[kept], 0, (state->pair_count - kept) * sizeof state->pairs[0]);
    state->pair_count = kept;
}

static uint32_t slot_of_matter(const itembook *book, const itembook_key *matter) {
    uint32_t slot = itembook_slot_of(book, matter);
    for (uint32_t step = 0; step < book->capacity && slot != ITEMBOOK_NONE; step++) {
        if (book->rows[slot].how != ITEMBOOK_DOUBLE) break;
        slot = itembook_slot_of(book, &book->rows[slot].other);
    }
    return slot != ITEMBOOK_NONE && book->rows[slot].how == ITEMBOOK_OPEN ? slot : ITEMBOOK_NONE;
}

static void put_in_order(itembook_state *state, uint32_t index, uint32_t pair) {
    for (; index > 0 && state->pairs[index - 1u] > pair; index--) state->pairs[index] = state->pairs[index - 1u];
    for (; index + 1u < state->pair_count && state->pairs[index + 1u] < pair; index++) state->pairs[index] = state->pairs[index + 1u];
    state->pairs[index] = pair;
}

static void hand_over_pair(const walk *way, uint32_t index, uint32_t other) {
    itembook_state *state = way->book->state;
    uint32_t waiter = state->pairs[index] >> WAITER_SHIFT;
    uint32_t pair = pair_of(waiter, other);
    if (reached(way, waiter) || same_pair(state, first_from(state, pair), pair)) return;
    put_in_order(state, index, pair | BY_DOUBLE);
}

void itembook_hand_over(const itembook *book, uint32_t slot, const itembook_key *matter) {
    uint32_t other = slot_of_matter(book, matter);
    walk way = {.book = book, .last = other};
    if (other == ITEMBOOK_NONE) return;
    reach_until(&way, other, ITEMBOOK_NONE);
    for (uint32_t index = 0; index < book->state->pair_count; index++) {
        if (other_of(book->state->pairs[index]) == slot) hand_over_pair(&way, index, other);
    }
    forget_walk(book->rows, other);
}

itembook_rc itembook_needs(const itembook *book, const itembook_need *fact) {
    uint32_t waiter = itembook_slot_of(book, &fact->item);
    uint32_t other = itembook_slot_of(book, &fact->other);
    if (waiter == ITEMBOOK_NONE || other == ITEMBOOK_NONE) return ITEMBOOK_NO_SUCH_ITEM;
    if (book->rows[waiter].how != ITEMBOOK_OPEN || book->rows[other].how != ITEMBOOK_OPEN) return ITEMBOOK_ITEM_CLOSED;
    return fact->waits ? add_pair(book, waiter, other) : drop_pair(book->state, pair_of(waiter, other));
}

bool itembook_waits(const itembook *book, const itembook_key *key) {
    uint32_t slot = itembook_slot_of(book, key);
    while (slot != ITEMBOOK_NONE) {
        uint32_t parent = book->rows[slot].parent;
        if (is_pair_of(book->state, first_from(book->state, pair_of(slot, 0)), slot)) return true;
        slot = parent == 0 ? ITEMBOOK_NONE : parent - 1u;
    }
    return false;
}

itembook_why itembook_waits_for(const itembook *book, const itembook_key *item, const itembook_key *other) {
    uint32_t waiter = itembook_slot_of(book, item);
    uint32_t awaited = itembook_slot_of(book, other);
    uint32_t pair;
    uint32_t index;
    if (waiter == ITEMBOOK_NONE || awaited == ITEMBOOK_NONE) return ITEMBOOK_WAITS_NOT;
    pair = pair_of(waiter, awaited);
    index = first_from(book->state, pair);
    if (!same_pair(book->state, index, pair)) return ITEMBOOK_WAITS_NOT;
    return book->state->pairs[index] == pair ? ITEMBOOK_WAITS_BY_NEED : ITEMBOOK_WAITS_BY_DOUBLE;
}
