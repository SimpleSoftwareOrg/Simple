#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/src/itembook_internal.h"

enum { SEARCH_HALVES = 2 };

enum { WAITER_SHIFT = 16, BY_DOUBLE = 1 << (ITEMBOOK_WHY_DOUBLE - 1) };

_Static_assert(ITEMBOOK_ROWS_MOST <= UINT16_MAX, "a slot fits into its part of a pair");
_Static_assert(ITEMBOOK_WHY_MOST == 16, "each reason has its bit");

typedef struct walk {
    const itembook *book;
    uint32_t last;
} walk;

static itembook_pair pair_of(uint32_t waiter, uint32_t other, uint32_t reasons) {
    if (waiter > UINT16_MAX || other > UINT16_MAX || reasons > UINT16_MAX) return (itembook_pair){0};
    return (itembook_pair){.waiter = waiter & UINT16_MAX, .other = other & UINT16_MAX, .reasons = reasons & UINT16_MAX};
}

static uint32_t order_of(const itembook_pair *pair) {
    return (uint32_t)pair->waiter << WAITER_SHIFT | pair->other;
}

static uint32_t first_from(const itembook_state *state, uint32_t order) {
    uint32_t first = 0;
    uint32_t end = state->pair_count;
    while (first < end) {
        uint32_t middle = first + (end - first) / SEARCH_HALVES;
        if (order_of(&state->pairs[middle]) < order) {
            first = middle + 1u;
        } else {
            end = middle;
        }
    }
    return first;
}

static bool is_pair_of(const itembook_state *state, uint32_t index, uint32_t waiter) {
    return index < state->pair_count && state->pairs[index].waiter == waiter;
}

static bool same_pair(const itembook_state *state, uint32_t index, uint32_t order) {
    return index < state->pair_count && order_of(&state->pairs[index]) == order;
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
    for (uint32_t index = first_from(state, slot << WAITER_SHIFT); is_pair_of(state, index, slot); index++) {
        reach_tree(way, state->pairs[index].other);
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

static itembook_rc add_pair(const itembook *book, uint32_t index, const itembook_pair *pair) {
    itembook_state *state = book->state;
    if (makes_ring(book, pair->waiter, pair->other)) return ITEMBOOK_RING;
    if (state->pair_count == ITEMBOOK_PAIRS_MOST) return ITEMBOOK_PAIRS_FULL;
    memmove(&state->pairs[index + 1u], &state->pairs[index], (state->pair_count - index) * sizeof state->pairs[0]);
    state->pairs[index] = *pair;
    state->pair_count++;
    return ITEMBOOK_APPLIED;
}

static itembook_rc add_reason(const itembook *book, const itembook_pair *pair) {
    uint32_t index = first_from(book->state, order_of(pair));
    itembook_pair *there = &book->state->pairs[index];
    if (!same_pair(book->state, index, order_of(pair))) return add_pair(book, index, pair);
    if ((there->reasons & pair->reasons) != 0) return ITEMBOOK_WAITS_ALREADY;
    there->reasons |= pair->reasons;
    return ITEMBOOK_APPLIED;
}

static void take_out(itembook_state *state, uint32_t index) {
    state->pair_count--;
    memmove(&state->pairs[index], &state->pairs[index + 1u], (state->pair_count - index) * sizeof state->pairs[0]);
    state->pairs[state->pair_count] = (itembook_pair){0};
}

static itembook_rc drop_reason(itembook_state *state, const itembook_pair *pair) {
    uint32_t index = first_from(state, order_of(pair));
    itembook_pair *there = &state->pairs[index];
    if (!same_pair(state, index, order_of(pair)) || (there->reasons & pair->reasons) == 0) return ITEMBOOK_DOES_NOT_WAIT;
    there->reasons ^= pair->reasons;
    if (there->reasons == 0) take_out(state, index);
    return ITEMBOOK_APPLIED;
}

void itembook_drop_pairs(itembook_state *state, uint32_t slot) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < state->pair_count; index++) {
        itembook_pair pair = state->pairs[index];
        if (pair.waiter == slot || pair.other == slot) continue;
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

static void put_in_order(itembook_state *state, uint32_t index, const itembook_pair *pair) {
    itembook_pair *pairs = state->pairs;
    uint32_t order = order_of(pair);
    for (; index > 0 && order_of(&pairs[index - 1u]) > order; index--) pairs[index] = pairs[index - 1u];
    for (; index + 1u < state->pair_count && order_of(&pairs[index + 1u]) < order; index++) pairs[index] = pairs[index + 1u];
    pairs[index] = *pair;
}

static void hand_over_pair(const walk *way, uint32_t index, uint32_t other) {
    itembook_state *state = way->book->state;
    itembook_pair pair = pair_of(state->pairs[index].waiter, other, BY_DOUBLE);
    uint32_t there = first_from(state, order_of(&pair));
    if (reached(way, pair.waiter)) return;
    if (same_pair(state, there, order_of(&pair))) {
        state->pairs[there].reasons |= BY_DOUBLE;
    } else {
        put_in_order(state, index, &pair);
    }
}

void itembook_hand_over(const itembook *book, uint32_t slot, const itembook_key *matter) {
    uint32_t other = slot_of_matter(book, matter);
    walk way = {.book = book, .last = other};
    if (other == ITEMBOOK_NONE) return;
    reach_until(&way, other, ITEMBOOK_NONE);
    for (uint32_t index = 0; index < book->state->pair_count; index++) {
        if (book->state->pairs[index].other == slot) hand_over_pair(&way, index, other);
    }
    forget_walk(book->rows, other);
}

itembook_rc itembook_needs(const itembook *book, const itembook_need *fact) {
    uint32_t waiter = itembook_slot_of(book, &fact->item);
    uint32_t other = itembook_slot_of(book, &fact->other);
    itembook_pair pair;
    if (waiter == ITEMBOOK_NONE || other == ITEMBOOK_NONE) return ITEMBOOK_NO_SUCH_ITEM;
    if (book->rows[waiter].how != ITEMBOOK_OPEN || book->rows[other].how != ITEMBOOK_OPEN) return ITEMBOOK_ITEM_CLOSED;
    if (fact->why == 0 || fact->why > ITEMBOOK_WHY_MOST) return ITEMBOOK_UNKNOWN_VALUE;
    pair = pair_of(waiter, other, 1u << (fact->why - 1u));
    return fact->waits ? add_reason(book, &pair) : drop_reason(book->state, &pair);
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

uint32_t itembook_waits_for(const itembook *book, const itembook_key *item, const itembook_key *other) {
    uint32_t waiter = itembook_slot_of(book, item);
    uint32_t awaited = itembook_slot_of(book, other);
    uint32_t order;
    uint32_t index;
    if (waiter == ITEMBOOK_NONE || awaited == ITEMBOOK_NONE) return 0;
    order = waiter << WAITER_SHIFT | awaited;
    index = first_from(book->state, order);
    return same_pair(book->state, index, order) ? book->state->pairs[index].reasons : 0;
}
